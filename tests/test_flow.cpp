#include "flow_config.h"
#include "flow_model.h"
#include "flow_paz_art.h"
#include "hotkey_chord.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

int g_passed = 0;
int g_failed = 0;

void require_true(bool cond, const char* msg) {
    if (!cond) {
        throw std::runtime_error(msg);
    }
}

void run_test(const char* name, void (*fn)()) {
    try {
        fn();
        ++g_passed;
        std::printf("[PASS] tests/test_flow.cpp::%s\n", name);
    } catch (const std::exception& ex) {
        ++g_failed;
        std::printf("[FAIL] tests/test_flow.cpp::%s -> %s\n", name, ex.what());
    }
}

std::wstring widen_utf8(const char* s) {
    if (!s || !*s) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring out(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out.data(), n);
    return out;
}

std::wstring make_temp_ini_path(const wchar_t* suffix) {
    wchar_t tmp_dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp_dir);
    return std::wstring(tmp_dir) + L"nax_flow_test_" + std::to_wstring(GetCurrentProcessId()) + L"_" + suffix + L".ini";
}

void default_config_uses_safe_disjoint_hotkeys_and_bounds() {
    const auto cfg = nax::flow::default_config();
    require_true(cfg.enabled, "Expected Enabled=true by default.");
    require_true(cfg.hotkey_menu == VK_F2, "Expected default menu hotkey to be F2.");
    require_true(cfg.hotkey_toggle == 0, "Expected default master toggle hotkey to be unbound.");
    require_true(nax::flow::is_safe_hotkey_vk(cfg.hotkey_menu), "Default menu hotkey must be safe.");
    require_true(cfg.skip_startup_cinematics, "Expected SkipStartupCinematics=true by default.");
    require_true(cfg.task_workers == nax::flow::kTaskWorkersAuto, "Expected WorkerThreadLimit=auto by default.");
    require_true(cfg.skip_phase_waits, "Expected SkipPostLoadSequenceWait=true by default.");
    require_true(cfg.fast_loading_sequence, "Expected FastLoadingSequence=true by default.");
    require_true(cfg.loading_sequence_speed == 20, "Expected LoadingSequenceSpeed=20 by default.");
    require_true(!cfg.skip_pass1_terrain_wait, "Expected SkipPass1TerrainWait=false (opt-in) by default.");
    require_true(cfg.fast_pso_hold, "Expected FastPsoHold=true by default.");
    require_true(cfg.boost_streaming_budgets, "Expected BoostStreamingBudgets=true by default.");
    require_true(cfg.streaming_budget_scale == 16, "Expected LoadStreamingMultiplier=16 by default.");
    require_true(!cfg.show_loading_cover, "Expected ShowLoadingCover=false by default.");
}

void parse_and_serialize_round_trip_with_bom_and_clamping() {
    std::string raw = "\xEF\xBB\xBF"
        "[General]\r\n"
        "Enabled=0\r\n"
        "Language=de\r\n"
        "OverlayOpacity=50\r\n"
        "[Startup]\r\n"
        "PreloadCapMB=99999\r\n"
        "WorkerThreadLimit=99\r\n"
        "[LoadingBoosts]\r\n"
        "FastLoadingSequence=0\r\n"
        "LoadingSequenceSpeed=999\r\n"
        "SkipPass1TerrainWait=1\r\n"
        "FastPsoHold=0\r\n"
        "LoadStreamingMultiplier=120\r\n"
        "[Hotkeys]\r\n"
        "ToggleMenu=None\r\n"
        "ToggleEnabled=F2\r\n";

    auto cfg = nax::flow::default_config();
    nax::flow::parse_config_string(raw, cfg);

    require_true(!cfg.enabled, "Enabled should parse false/0.");
    require_true(cfg.language == nax::flow::UiLanguage::German, "Language should parse German.");
    require_true(cfg.overlay_opacity == nax::flow::kMinOverlayOpacity, "OverlayOpacity should clamp to minimum.");
    require_true(cfg.asset_prewarm_cap_mb == nax::flow::kMaxPrewarmCapMb, "PreloadCapMB should clamp to max.");
    require_true(cfg.task_workers == nax::flow::kMaxExplicitTaskWorkers, "WorkerThreadLimit should clamp to 12.");
    require_true(!cfg.fast_loading_sequence, "FastLoadingSequence should parse false/0.");
    require_true(cfg.loading_sequence_speed == nax::flow::kMaxLoadingSequenceSpeed, "LoadingSequenceSpeed should clamp to 40.");
    require_true(cfg.skip_pass1_terrain_wait, "SkipPass1TerrainWait should parse true/1.");
    require_true(!cfg.fast_pso_hold, "FastPsoHold should parse false/0.");
    require_true(cfg.streaming_budget_scale == nax::flow::kMaxStreamingBudgetScale, "LoadStreamingMultiplier should clamp to 64.");
    require_true(cfg.hotkey_menu == VK_F2, "ToggleMenu must never become unbound.");
    require_true(cfg.hotkey_toggle == 0, "ToggleEnabled colliding with ToggleMenu must be cleared.");

    const std::string serialized = nax::flow::serialize_config(cfg);
    auto reparsed = nax::flow::default_config();
    nax::flow::parse_config_string(serialized, reparsed);
    require_true(reparsed.enabled == cfg.enabled, "Round-trip Enabled mismatch.");
    require_true(reparsed.language == cfg.language, "Round-trip Language mismatch.");
    require_true(reparsed.task_workers == cfg.task_workers, "Round-trip WorkerThreadLimit mismatch.");
    require_true(reparsed.fast_loading_sequence == cfg.fast_loading_sequence, "Round-trip FastLoadingSequence mismatch.");
    require_true(reparsed.loading_sequence_speed == cfg.loading_sequence_speed, "Round-trip LoadingSequenceSpeed mismatch.");
    require_true(reparsed.skip_pass1_terrain_wait == cfg.skip_pass1_terrain_wait, "Round-trip SkipPass1TerrainWait mismatch.");
    require_true(reparsed.fast_pso_hold == cfg.fast_pso_hold, "Round-trip FastPsoHold mismatch.");
    require_true(reparsed.streaming_budget_scale == cfg.streaming_budget_scale, "Round-trip LoadStreamingMultiplier mismatch.");
}

void unsafe_hotkeys_rejected_and_atomic_save_round_trips() {
    require_true(!nax::flow::is_safe_hotkey_vk(VK_LBUTTON), "LBUTTON must be rejected.");
    require_true(!nax::flow::is_safe_hotkey_vk(VK_ESCAPE), "ESCAPE must be rejected.");
    require_true(!nax::flow::is_safe_hotkey_vk(VK_SHIFT), "SHIFT must be rejected.");
    require_true(nax::flow::is_safe_hotkey_vk(VK_F2), "F2 must be accepted.");
    require_true(nax::flow::is_safe_hotkey_vk(VK_XBUTTON1), "Mouse4 must be accepted.");

    const std::wstring path = make_temp_ini_path(L"atomic");
    DeleteFileW(path.c_str());

    auto cfg = nax::flow::default_config();
    cfg.streaming_budget_scale = 16;
    cfg.hotkey_toggle = VK_PAUSE;
    require_true(nax::flow::save_config_file_atomic(path, cfg), "Atomic save must succeed.");

    auto loaded = nax::flow::default_config();
    require_true(nax::flow::reload_config_file(path, loaded), "Reload after atomic save must succeed.");
    require_true(loaded.streaming_budget_scale == 16, "Loaded LoadStreamingMultiplier must match.");
    require_true(loaded.hotkey_toggle == VK_PAUSE, "Loaded ToggleEnabled hotkey must match.");

    DeleteFileW(path.c_str());
    DeleteFileW((path + L".tmp").c_str());
}

void task_workers_auto_and_explicit_clamping_respects_cpu_count() {
    require_true(nax::flow::resolve_effective_task_workers(-1, 32) == 0, "Engine default mode must return 0.");
    require_true(nax::flow::resolve_effective_task_workers(0, 8) == 0, "Auto mode on <12 logical CPUs must return 0.");
    require_true(nax::flow::resolve_effective_task_workers(0, 12) == 6, "Auto mode on 12 logical CPUs must return 6.");
    require_true(nax::flow::resolve_effective_task_workers(0, 16) == 8, "Auto mode on 16 logical CPUs must return 8.");
    require_true(nax::flow::resolve_effective_task_workers(0, 32) == 12, "Auto mode on 32 logical CPUs must cap at 12.");
    require_true(nax::flow::resolve_effective_task_workers(10, 8) == 6, "Explicit mode must leave at least 2 threads headroom.");
    require_true(nax::flow::resolve_effective_task_workers(8, 2) == 0, "Tiny CPU counts (<4) must not override workers.");
}

void streaming_budget_scaling_prevents_overflow_and_handles_non_positive() {
    require_true(nax::flow::compute_scaled_budget(1000, 8) == 8000, "Normal budget scaling must multiply cleanly.");
    require_true(nax::flow::compute_scaled_budget(1000, 1) == 1000, "Scale 1x must return original value.");
    require_true(nax::flow::compute_scaled_budget(0, 16) == 0, "Zero budget must remain zero.");
    require_true(nax::flow::compute_scaled_budget(-5, 16) == -5, "Negative budget must remain unchanged.");
    require_true(
        nax::flow::compute_scaled_budget(std::numeric_limits<int32_t>::max() / 2, 10) == std::numeric_limits<int32_t>::max(),
        "Large budget multiplication must saturate to INT32_MAX without UB.");

    require_true(nax::flow::compute_scaled_batch_cap(16, 16, 512) == 256, "16x batch cap scaling must yield 256.");
    require_true(nax::flow::compute_scaled_batch_cap(16, 64, 512) == 512, "64x batch cap scaling must clamp at 512.");
    require_true(nax::flow::compute_scaled_batch_cap(16, 1, 512) == 16, "Scale 1x batch cap must remain 16.");
    require_true(nax::flow::compute_scaled_batch_cap(0, 16, 512) == 0, "Zero batch cap must remain unchanged.");
    require_true(nax::flow::compute_scaled_batch_cap(-1, 16, 512) == -1, "Negative batch cap must remain unchanged.");
}

void loading_boost_state_machine_applies_and_always_restores() {
    nax::flow::LoadingBoostStateMachine sm;

    // Idle before loading starts (state=0)
    auto r0 = sm.update(true, true, 0, 25, 1000);
    require_true(r0.boost_action == nax::flow::BoostAction::None, "No boost when idle.");
    require_true(!sm.is_loading() && !sm.is_boost_applied(), "Not loading when state=0.");

    // Loading starts (state=4)
    auto r1 = sm.update(true, true, 4, 25, 2000);
    require_true(r1.load_started, "Expected load_started edge.");
    require_true(r1.boost_action == nax::flow::BoostAction::Apply, "Expected Apply when loading starts.");
    require_true(sm.is_boost_applied(), "Boost should be marked active.");

    // Mid-load tick does not re-apply
    auto r2 = sm.update(true, true, 12, 25, 3500);
    require_true(r2.boost_action == nax::flow::BoostAction::None, "Must not re-apply boost mid-load.");
    require_true(r2.active_elapsed_ms == 1500, "Active elapsed time must track load start.");

    // Live disable mid-load immediately restores
    auto r3 = sm.update(false, true, 15, 25, 4000);
    require_true(r3.boost_action == nax::flow::BoostAction::Restore, "Live disable mid-load must immediately Restore.");
    require_true(!sm.is_boost_applied(), "Boost flag must clear after Restore.");

    // Re-enable mid-load re-applies cleanly
    auto r4 = sm.update(true, true, 18, 25, 4500);
    require_true(r4.boost_action == nax::flow::BoostAction::Apply, "Re-enable mid-load must Apply.");

    // Terminal state (25) restores and records load duration
    auto r5 = sm.update(true, true, 25, 25, 7250);
    require_true(r5.load_finished, "Expected load_finished edge at terminal state 25.");
    require_true(r5.boost_action == nax::flow::BoostAction::Restore, "Terminal state must Restore boosts.");
    require_true(r5.finished_duration_ms == 5250, "Load duration must equal end - start.");
    require_true(sm.completed_loads() == 1, "Completed load count must increment.");
}

void skip_phase_waits_and_stage_profiler_track_exact_stages() {
    // Sequence handle -1 means no active sequence wait in any stage.
    require_true(!nax::flow::should_skip_loading_phase_wait(4, -1, 0), "Handle -1 must never skip stage 4.");
    require_true(!nax::flow::should_skip_loading_phase_wait(10, -1, 0), "Handle -1 must never skip stage 10.");
    require_true(!nax::flow::should_skip_loading_phase_wait(21, -1, 0), "Handle -1 must never skip stage 21.");

    // Stages 4 and 10 gate scene flush and terrain streaming-origin relocation and must never be skipped;
    // only post-load Stage 21 (phase 3, verified at 0x8C1BE2) may advance after terrain/textures finish loading.
    require_true(nax::flow::required_loading_sequence_phase(4) == 0u, "Stage 4 must never be skipped.");
    require_true(nax::flow::required_loading_sequence_phase(10) == 0u, "Stage 10 must never be skipped.");
    require_true(nax::flow::required_loading_sequence_phase(21) == 3u, "Stage 21 requires phase 3.");
    require_true(nax::flow::required_loading_sequence_phase(13) == 0u, "Stage 13 requires no phase skip.");
    require_true(!nax::flow::should_skip_loading_phase_wait(4, 7, 0), "Stage 4 phase 0 must NOT trigger skip.");
    require_true(!nax::flow::should_skip_loading_phase_wait(10, 7, 1), "Stage 10 phase 1 must NOT trigger skip.");
    require_true(nax::flow::should_skip_loading_phase_wait(21, 7, 2), "Stage 21 phase 2 must trigger skip.");
    require_true(!nax::flow::should_skip_loading_phase_wait(21, 7, 3), "Stage 21 phase 3 already passed.");
    require_true(!nax::flow::should_skip_loading_phase_wait(13, 7, 0), "Non-sequence stages like 13 must not trigger phase skip.");

    // Stage profiler accumulates durations and formats concise summary.
    nax::flow::LoadingStageProfiler prof;
    prof.begin_load(1, 1000);
    prof.sample(4, 1020);
    prof.sample(13, 1220);
    prof.sample(16, 2220);
    prof.finish_load(4720);
    require_true(prof.stage_duration_ms(1) == 20, "Stage 1 duration should be 20 ms.");
    require_true(prof.stage_duration_ms(4) == 200, "Stage 4 duration should be 200 ms.");
    require_true(prof.stage_duration_ms(13) == 1000, "Stage 13 duration should be 1000 ms.");
    require_true(prof.stage_duration_ms(16) == 2500, "Stage 16 duration should be 2500 ms.");
    const std::string summary = prof.format_summary(50);
    require_true(summary == "st4=200ms st13=1000ms st16=2500ms", "Profiler summary must filter stages <50 ms.");
}

void pass1_terrain_skip_and_pass_wrap_strictly_guard_pass2_and_fast_travel() {
    // 1. Supervisor arming gate allows arming ONLY during Pass 1 of the initial save load on map 0 (completed_loads==1, !world_entered, pass==1, max_stage<17, map==0).
    require_true(nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 1, 13, true, 0), "Pass 1 map 0 stage 13 must allow arming.");
    require_true(nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 1, 16, true, 0), "Pass 1 map 0 stage 16 must allow arming.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 1, 13, false, 0), "Unreadable map_id must fail closed.");
    require_true(nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 1, 13, true, 3), "Pass 1 transition map (map_id=3) stage 13 must allow arming.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 1, 13, true, 1), "Real Pywel world map (map_id=1) must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(false, true, true, false, 1, 1, 13, true, 0), "Disabled mod must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, false, true, false, 1, 1, 13, true, 0), "Disabled feature must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, false, false, 1, 1, 13, true, 0), "Not-loading must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, true, 1, 1, 13, true, 0), "In-world fast travel (world_entered=true) must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 0, 1, 13, true, 0), "Boot title load (completed_loads=0) must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 2, 1, 13, true, 0), "Subsequent loads (completed_loads>=2) must never arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 2, 13, true, 0), "Pass 2 must NEVER arm.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, true, false, 1, 1, 17, true, 0), "Once stage 17 is reached, arming must stay false.");

    // 2. Shared hook decision helper (called directly by terrain_ready_hook): skips stage 13 once, skips stage 16 once AND self-disarms immediately.
    auto d13 = nax::flow::evaluate_pass1_terrain_hook_call(true, 0, 13, 0);
    require_true(d13.skip_call && !d13.disarm_hook && d13.next_last_skipped_stage == 13u, "Pass 1 stage 13 must skip once and advance latch to 13.");
    auto d13_dup = nax::flow::evaluate_pass1_terrain_hook_call(true, 0, 13, 13);
    require_true(!d13_dup.skip_call && !d13_dup.disarm_hook, "Duplicate stage 13 call must not re-skip.");
    auto d16_flag1 = nax::flow::evaluate_pass1_terrain_hook_call(true, 1, 16, 13);
    require_true(!d16_flag1.skip_call && !d16_flag1.disarm_hook, "Non-zero arg_flag must always call native.");
    auto d16 = nax::flow::evaluate_pass1_terrain_hook_call(true, 0, 16, 13);
    require_true(d16.skip_call && d16.disarm_hook && d16.next_last_skipped_stage == 16u, "Pass 1 stage 16 must skip once and immediately self-disarm.");
    // Even if supervisor was stalled and armed stayed true, Pass 2 stage 13 (< 16) and Pass 2 stage 16 (== 16) can NEVER skip.
    auto d_p2_13 = nax::flow::evaluate_pass1_terrain_hook_call(true, 0, 13, 16);
    require_true(!d_p2_13.skip_call && d_p2_13.disarm_hook, "Backward wrap to stage 13 after stage 16 must reject and self-disarm.");
    auto d_p2_16 = nax::flow::evaluate_pass1_terrain_hook_call(true, 0, 16, 16);
    require_true(!d_p2_16.skip_call, "Pass 2 stage 16 with latch at 16 must NEVER skip.");
    auto d17 = nax::flow::evaluate_pass1_terrain_hook_call(true, 0, 17, 13);
    require_true(!d17.skip_call && d17.disarm_hook, "Observing stage 17 inside hook must immediately self-disarm.");
    auto d_disarmed = nax::flow::evaluate_pass1_terrain_hook_call(false, 0, 13, 0);
    require_true(!d_disarmed.skip_call && !d_disarmed.disarm_hook, "Disarmed hook must always call native.");

    // 3. LoadingBoostStateMachine detects Pass 1 -> Pass 2 wrap cleanly even on fast wraps (e.g. 22 -> 10) without ending the load early.
    nax::flow::LoadingBoostStateMachine sm;
    sm.update(true, true, 1, 25, 1000);  // Boot load
    sm.update(true, true, 25, 25, 3000); // Boot load finished -> completed_loads == 1
    require_true(sm.completed_loads() == 1u, "Expected 1 completed boot load.");

    auto s1 = sm.update(true, true, 1, 25, 5000);
    require_true(s1.load_started && !s1.pass_wrapped, "Save load starts Pass 1.");
    require_true(sm.current_pass() == 1u && sm.max_stage_seen_in_load() == 1u, "Pass 1 initialized.");

    sm.update(true, true, 13, 25, 6000);
    sm.update(true, true, 17, 25, 6200);
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, sm.is_loading(), false, sm.completed_loads(), sm.current_pass(), sm.max_stage_seen_in_load(), true, 0),
        "Reaching stage 17 must immediately disarm Pass 1 terrain skip before Pass 2 begins.");

    sm.update(true, true, 22, 25, 7000);
    auto wrap = sm.update(true, true, 10, 25, 11000);
    require_true(wrap.pass_wrapped && !wrap.load_finished, "Fast stage wrap from 22 to 10 must trigger pass_wrapped without ending load.");
    require_true(wrap.completed_pass == 1u && wrap.completed_pass_duration_ms == 6000u, "Pass 1 duration must equal 6000 ms.");
    require_true(sm.current_pass() == 2u && sm.max_stage_seen_in_load() == 22u, "Pass must increment to 2 and preserve max_stage_seen.");
    require_true(!nax::flow::should_arm_pass1_terrain_skip(true, true, sm.is_loading(), false, sm.completed_loads(), sm.current_pass(), sm.max_stage_seen_in_load(), true, 0),
        "Pass 2 must stay disarmed.");

    auto done = sm.update(true, true, 25, 25, 20000);
    require_true(done.load_finished && done.completed_pass == 2u && done.completed_pass_duration_ms == 9000u && done.finished_duration_ms == 15000u,
        "Terminal stage 25 must report Pass 2 duration (9000 ms) and total load duration (15000 ms).");
    require_true(sm.current_pass() == 0u && sm.max_stage_seen_in_load() == 0u, "State must reset cleanly after load_finished.");
}

void fast_loading_sequence_predicate_gates_on_stage22_pso_actors_and_handle() {
    // Stage 4 (seq_phase < 1) and Stage 10 (seq_phase < 2) accelerate loading sequences legitimately without faking seq_phase.
    require_true(nax::flow::should_accelerate_loading_sequence(true, true, 20, 4, 25, 9, 0, false, false),
        "Stage 4 with seq_phase 0 and valid seqHandle must allow acceleration.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 4, 25, 9, 1, true, true),
        "Stage 4 with seq_phase >= 1 must restore 1x speed.");
    require_true(nax::flow::should_accelerate_loading_sequence(true, true, 20, 10, 25, 9, 1, false, false),
        "Stage 10 with seq_phase < 2 and valid seqHandle must allow acceleration.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 10, 25, 9, 2, true, true),
        "Stage 10 with seq_phase >= 2 must restore 1x speed.");

    // Stage 22 requires psoPending==0 and blockingActors==0.
    require_true(nax::flow::should_accelerate_loading_sequence(true, true, 20, 22, 25, 9, 3, true, true),
        "Stage 22 with psoPending=0, blockingActors=0, and valid seqHandle must allow acceleration.");
    require_true(!nax::flow::should_accelerate_loading_sequence(false, true, 20, 22, 25, 9, 3, true, true), "Disabled mod must not accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, false, 20, 22, 25, 9, 3, true, true), "Disabled feature must not accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 1, 22, 25, 9, 3, true, true), "Speed scale 1x must not accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 16, 25, 9, 2, true, true), "Non-sequence stages like 16 must not accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 25, 25, 9, 3, true, true), "Terminal stage 25 (live play) must NEVER accelerate cutscenes.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 0, 25, 9, 0, true, true), "Idle stage 0 must NEVER accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 22, 25, -1, 3, true, true), "Invalid handle -1 must not accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 4, 25, -1, 0, true, true), "Stage 4 with invalid handle -1 must not accelerate.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 22, 25, 9, 3, false, true), "Pending PSOs must hold Stage 22 sequence at 1x.");
    require_true(!nax::flow::should_accelerate_loading_sequence(true, true, 20, 22, 25, 9, 3, true, false), "Blocking actors must hold Stage 22 sequence at 1x.");
}

void multi_key_modifier_hotkeys_parse_format_reject_unsafe_and_match_exact_edges() {
    uint32_t chord = 0;
    require_true(nax::flow::parse_hotkey_value("Alt+F2", chord), "Alt+F2 must parse.");
    require_true(chord == nax::hk::make_chord(VK_F2, nax::hk::kModAlt), "Alt+F2 chord encoding mismatch.");
    require_true(nax::flow::hotkey_name(chord) == "Alt+F2", "Alt+F2 canonical formatting mismatch.");

    uint32_t chord_space = 0;
    require_true(nax::flow::parse_hotkey_value("ctrl alt f2", chord_space), "Space-separated Ctrl Alt F2 must parse.");
    require_true(chord_space == nax::hk::make_chord(VK_F2, nax::hk::kModCtrl | nax::hk::kModAlt), "Ctrl+Alt+F2 encoding mismatch.");
    require_true(nax::flow::hotkey_name(chord_space) == "Ctrl+Alt+F2", "Ctrl+Alt+F2 canonical formatting mismatch.");

    uint32_t chord_mouse = 0;
    require_true(nax::flow::parse_hotkey_value("Shift + Ctrl + Mouse4", chord_mouse), "Shift+Ctrl+Mouse4 must parse.");
    require_true(nax::flow::hotkey_name(chord_mouse) == "Ctrl+Shift+Mouse4", "Modifier order must normalize to Ctrl+Alt+Shift.");

    // Unsafe system combos and malformed chords must be rejected.
    uint32_t bad = 0;
    require_true(!nax::flow::parse_hotkey_value("Alt+F4", bad), "Alt+F4 must be rejected.");
    require_true(!nax::flow::parse_hotkey_value("Ctrl+Alt+Delete", bad), "Ctrl+Alt+Delete must be rejected.");
    require_true(!nax::flow::parse_hotkey_value("Alt+Tab", bad), "Alt+Tab must be rejected.");
    require_true(!nax::flow::parse_hotkey_value("Alt+Enter", bad), "Alt+Enter must be rejected.");
    require_true(!nax::flow::parse_hotkey_value("Alt", bad), "Modifier-only Alt must be rejected.");
    require_true(!nax::flow::parse_hotkey_value("Ctrl+Shift", bad), "Modifier-only Ctrl+Shift must be rejected.");
    require_true(!nax::flow::parse_hotkey_value("F2+F3", bad), "Multiple primary keys must be rejected.");

    // Exact modifier rising-edge evaluation: Alt+F2 must NOT fire on bare F2 or Ctrl+Alt+F2, and releasing Alt before F2 must not re-fire.
    bool prev = false;
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, true, 0u, prev), "Bare F2 must not fire Alt+F2.");
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, false, 0u, prev), "Key release resets prev.");
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, true, nax::hk::kModCtrl | nax::hk::kModAlt, prev), "Extra Ctrl must not fire Alt+F2.");
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, false, nax::hk::kModAlt, prev), "Release resets prev.");
    require_true(nax::hk::evaluate_chord_rising_edge(chord, true, nax::hk::kModAlt, prev), "Exact Alt+F2 rising edge must fire.");
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, true, nax::hk::kModAlt, prev), "Held Alt+F2 must not repeat.");
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, true, 0u, prev), "Releasing Alt while F2 is still held must not fire.");
    require_true(!nax::hk::evaluate_chord_rising_edge(chord, true, nax::hk::kModAlt, prev), "Re-pressing Alt while F2 stays held must not phantom-fire.");

    // INI round-trip preserves Alt+F2 and Ctrl+F2 as distinct non-colliding bindings.
    auto cfg = nax::flow::default_config();
    nax::flow::parse_config_string("[Hotkeys]\r\nToggleMenu=Alt+F2\r\nToggleEnabled=Ctrl+F2\r\n", cfg);
    require_true(cfg.hotkey_menu == nax::hk::make_chord(VK_F2, nax::hk::kModAlt), "INI ToggleMenu=Alt+F2 mismatch.");
    require_true(cfg.hotkey_toggle == nax::hk::make_chord(VK_F2, nax::hk::kModCtrl), "INI ToggleEnabled=Ctrl+F2 must not collide with Alt+F2.");
    const std::string ser = nax::flow::serialize_config(cfg);
    require_true(ser.find("ToggleMenu=Alt+F2") != std::string::npos, "Serialized INI must contain ToggleMenu=Alt+F2.");
    require_true(ser.find("ToggleEnabled=Ctrl+F2") != std::string::npos, "Serialized INI must contain ToggleEnabled=Ctrl+F2.");
}

void dialogue_fast_forward_gating_and_config_round_trip_restore_outside_dialogues() {
    // Active during dialogue/cutscene phases (0x02, 0x04, 0x05) or when Fast-Forward hold flag is set.
    require_true(nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x04u, false),
        "Dialogue uiPhase 0x04 must arm Fast-Forward speed boost.");
    require_true(nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x05u, false),
        "Dialogue uiPhase 0x05 must arm Fast-Forward speed boost.");
    require_true(nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x02u, false),
        "Dialogue uiPhase 0x02 must arm Fast-Forward speed boost.");
    require_true(nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x11u, true),
        "Active native Fast-Forward hold must apply boost regardless of uiPhase.");

    // Auto-restores to vanilla outside dialogues (normal gameplay 0x11, pause/settings 0x0D/0x10, loading, title, disabled).
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x11u, false),
        "Normal gameplay without hold must restore vanilla speed.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x0Du, false),
        "Pause/Settings menu (0x0D) must restore vanilla speed so GameOption saves stay clean.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x0Du, true),
        "Pause/Settings menu (0x0D) must restore vanilla speed even when hold flag stays true.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x10u, false),
        "Menu phase (0x10) must restore vanilla speed.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, false, 0x10u, true),
        "Menu phase (0x10) must restore vanilla speed even when hold flag stays true.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, true, true, 0x04u, true),
        "Loading screen must never hold dialogue fast-forward boost.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 8, false, false, 0x04u, true),
        "Title/pre-world state must never apply dialogue fast-forward boost.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(false, true, 8, true, false, 0x04u, true),
        "Disabled mod must restore vanilla speed.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, false, 8, true, false, 0x04u, true),
        "Disabled feature must restore vanilla speed.");
    require_true(!nax::flow::should_apply_dialogue_fast_forward(true, true, 1, true, false, 0x04u, true),
        "Speed below minimum (2x) must not apply boost.");

    // INI defaults, clamping, and round-trip.
    auto cfg = nax::flow::default_config();
    require_true(cfg.fast_dialogue_forward, "FastDialogueForward should default to enabled.");
    require_true(cfg.dialogue_fast_forward_speed == 8, "DialogueFastForwardSpeed should default to 8x.");

    nax::flow::parse_config_string("[Dialogue]\r\nFastDialogueForward=0\r\nDialogueFastForwardSpeed=99\r\n", cfg);
    require_true(!cfg.fast_dialogue_forward, "Parsed FastDialogueForward=0 mismatch.");
    require_true(cfg.dialogue_fast_forward_speed == nax::flow::kMaxDialogueFastForwardSpeed,
        "Out-of-range DialogueFastForwardSpeed must clamp to max.");

    const std::string ser = nax::flow::serialize_config(cfg);
    require_true(ser.find("FastDialogueForward=0") != std::string::npos, "Serialized INI missing FastDialogueForward=0.");
    require_true(ser.find("DialogueFastForwardSpeed=20") != std::string::npos, "Serialized INI missing clamped DialogueFastForwardSpeed=20.");
}

void paz_pamt_parser_decodes_trie_and_rejects_truncated_buffers() {
    auto push_u32 = [](std::vector<uint8_t>& v, uint32_t x) {
        v.push_back(static_cast<uint8_t>(x & 0xFFu));
        v.push_back(static_cast<uint8_t>((x >> 8) & 0xFFu));
        v.push_back(static_cast<uint8_t>((x >> 16) & 0xFFu));
        v.push_back(static_cast<uint8_t>((x >> 24) & 0xFFu));
    };

    // Build a minimal synthetic .pamt with 1 paz, 2 folders (ui/splashscreen, ui/texture/image/knowledgeimage), 2 files.
    std::vector<uint8_t> ftrie;
    const std::string f0 = "ui/";
    const std::string f1 = "splashscreen";
    const std::string f2 = "texture/image/knowledgeimage";
    // node 0 @ 0: delta=0, len=3, "ui/"
    ftrie.push_back(0);
    ftrie.push_back(static_cast<uint8_t>(f0.size()));
    ftrie.insert(ftrie.end(), f0.begin(), f0.end());
    // node 1 @ 5: delta=5 (parent=0), len=12, "splashscreen"
    const uint32_t off_f1 = static_cast<uint32_t>(ftrie.size());
    ftrie.push_back(static_cast<uint8_t>(off_f1));
    ftrie.push_back(static_cast<uint8_t>(f1.size()));
    ftrie.insert(ftrie.end(), f1.begin(), f1.end());
    // node 2 @ 19: delta=19 (parent=0), len=28, "texture/image/knowledgeimage"
    const uint32_t off_f2 = static_cast<uint32_t>(ftrie.size());
    ftrie.push_back(static_cast<uint8_t>(off_f2));
    ftrie.push_back(static_cast<uint8_t>(f2.size()));
    ftrie.insert(ftrie.end(), f2.begin(), f2.end());

    std::vector<uint8_t> ntrie;
    const std::string n0 = "SplashScreen_0";
    const std::string n1 = "CD_KnowledgeImage_Knowledge_Node_Hernand";
    ntrie.push_back(0);
    ntrie.push_back(static_cast<uint8_t>(n0.size()));
    ntrie.insert(ntrie.end(), n0.begin(), n0.end());
    const uint32_t off_n1 = static_cast<uint32_t>(ntrie.size());
    ntrie.push_back(0);
    ntrie.push_back(static_cast<uint8_t>(n1.size()));
    ntrie.insert(ntrie.end(), n1.begin(), n1.end());

    std::vector<uint8_t> pamt;
    push_u32(pamt, 1u); // uid
    push_u32(pamt, 1u); // paz_cnt
    push_u32(pamt, 0u); // ts
    push_u32(pamt, 0u); push_u32(pamt, 0u); push_u32(pamt, 1024u); // paz[0]
    push_u32(pamt, static_cast<uint32_t>(ftrie.size()));
    pamt.insert(pamt.end(), ftrie.begin(), ftrie.end());
    push_u32(pamt, static_cast<uint32_t>(ntrie.size()));
    pamt.insert(pamt.end(), ntrie.begin(), ntrie.end());
    push_u32(pamt, 2u); // folder count
    push_u32(pamt, 0u); push_u32(pamt, off_f1); push_u32(pamt, 0u); push_u32(pamt, 1u);
    push_u32(pamt, 0u); push_u32(pamt, off_f2); push_u32(pamt, 1u); push_u32(pamt, 1u);
    push_u32(pamt, 2u); // file count
    // file 0: splashscreen_0 in paz 2
    push_u32(pamt, 0u); push_u32(pamt, 0x1000u); push_u32(pamt, 934364u); push_u32(pamt, 934364u); push_u32(pamt, 2u);
    // file 1: knowledge_node_hernand in paz 3
    push_u32(pamt, off_n1); push_u32(pamt, 0x2000u); push_u32(pamt, 131200u); push_u32(pamt, 131200u); push_u32(pamt, 3u);

    std::unordered_map<std::string, nax::flow::PazArtEntry> out;
    require_true(nax::flow::parse_pamt_art_entries(pamt.data(), pamt.size(), L"C:\\Game\\0012", out),
        "Synthetic .pamt must parse cleanly.");
    require_true(out.size() == 2u, "Synthetic .pamt must yield 2 artwork entries.");
    require_true(out.count("splashscreen_0") == 1u && out["splashscreen_0"].is_png &&
                 out["splashscreen_0"].paz_path == L"C:\\Game\\0012\\2.paz",
        "splashscreen_0 entry must lowercase key, mark PNG, and resolve paz 2.");
    require_true(out.count("cd_knowledgeimage_knowledge_node_hernand") == 1u &&
                 !out["cd_knowledgeimage_knowledge_node_hernand"].is_png &&
                 out["cd_knowledgeimage_knowledge_node_hernand"].offset == 0x2000u,
        "knowledgeimage entry must lowercase key and preserve offset.");

    // Truncated buffer must fail cleanly without reading out of bounds.
    std::unordered_map<std::string, nax::flow::PazArtEntry> bad_out;
    require_true(!nax::flow::parse_pamt_art_entries(pamt.data(), pamt.size() / 2u, L"C:\\Game\\0012", bad_out),
        "Truncated .pamt buffer must be rejected.");
}

void lz4_block_decompressor_handles_literals_rle_matches_and_rejects_corrupt_input() {
    // LZ4 block: 2 literals ("AB"), then match offset=2, match_len=4+2=6 -> "ABABABAB".
    const uint8_t valid_block[] = {0x22, 'A', 'B', 0x02, 0x00};
    uint8_t out[16]{};
    size_t written = 0;
    require_true(nax::flow::lz4_decompress_block(valid_block, sizeof(valid_block), out, sizeof(out), written),
        "Valid LZ4 overlapping RLE block must decompress.");
    require_true(written == 8u && std::string(reinterpret_cast<const char*>(out), written) == "ABABABAB",
        "LZ4 overlapping match output mismatch.");

    // Zero offset must be rejected.
    const uint8_t zero_off[] = {0x10, 'A', 0x00, 0x00};
    require_true(!nax::flow::lz4_decompress_block(zero_off, sizeof(zero_off), out, sizeof(out), written),
        "LZ4 zero offset must fail cleanly.");

    // Offset beyond output start must be rejected.
    const uint8_t oob_off[] = {0x10, 'A', 0x05, 0x00};
    require_true(!nax::flow::lz4_decompress_block(oob_off, sizeof(oob_off), out, sizeof(out), written),
        "LZ4 out-of-range offset must fail cleanly.");

    // Destination overflow must be rejected.
    uint8_t tiny[4]{};
    require_true(!nax::flow::lz4_decompress_block(valid_block, sizeof(valid_block), tiny, sizeof(tiny), written),
        "LZ4 destination buffer overflow must fail cleanly.");

    // Truncated match-length extension (token low nibble == 15 with no terminating byte < 255) must fail cleanly.
    const uint8_t trunc_ext[] = {0x1F, 'A', 0x01, 0x00, 0xFF};
    require_true(!nax::flow::lz4_decompress_block(trunc_ext, sizeof(trunc_ext), out, sizeof(out), written),
        "LZ4 truncated match-length extension must fail cleanly.");
}

void dds_dxt1_and_dxt5_decoder_handles_raw_lz4_and_rejects_malformed_headers() {
    auto make_dds_header = [](uint32_t w, uint32_t h, const char* fourcc) {
        std::vector<uint8_t> dds(128, 0);
        std::memcpy(dds.data(), "DDS ", 4);
        uint32_t sz = 124;
        std::memcpy(dds.data() + 4, &sz, 4);
        std::memcpy(dds.data() + 12, &h, 4);
        std::memcpy(dds.data() + 16, &w, 4);
        std::memcpy(dds.data() + 84, fourcc, 4);
        return dds;
    };

    // Uncompressed 4x4 DXT1 solid red (RGB565 0xF800) with all pixel indices = 0.
    std::vector<uint8_t> dxt1 = make_dds_header(4, 4, "DXT1");
    const uint8_t blk1[8] = {0x00, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    dxt1.insert(dxt1.end(), blk1, blk1 + 8);
    nax::flow::DecodedArtImage img1{};
    require_true(nax::flow::decode_dds_bgra(dxt1.data(), dxt1.size(), static_cast<uint32_t>(dxt1.size()), img1),
        "Uncompressed 4x4 DXT1 must decode cleanly.");
    require_true(img1.valid() && img1.width == 4u && img1.height == 4u, "DXT1 dimensions mismatch.");
    require_true(img1.bgra[0] == 0u && img1.bgra[1] == 0u && img1.bgra[2] == 255u && img1.bgra[3] == 255u,
        "DXT1 decoded red pixel BGRA mismatch.");

    // Uncompressed 4x4 DXT1 with c0 <= c1 (3-color + transparent-black mode): c0=0x0000 (black), c1=0xFFFF (white), index 2 -> midpoint ~127, index 3 -> (0,0,0,0).
    std::vector<uint8_t> dxt1_3c = make_dds_header(4, 4, "DXT1");
    // Pixel 0 = idx 2 (0b10), Pixel 1 = idx 3 (0b11) -> first byte 0b00001110 = 0x0E.
    const uint8_t blk1_3c[8] = {0x00, 0x00, 0xFF, 0xFF, 0x0E, 0x00, 0x00, 0x00};
    dxt1_3c.insert(dxt1_3c.end(), blk1_3c, blk1_3c + 8);
    nax::flow::DecodedArtImage img1_3c{};
    require_true(nax::flow::decode_dds_bgra(dxt1_3c.data(), dxt1_3c.size(), static_cast<uint32_t>(dxt1_3c.size()), img1_3c),
        "DXT1 3-color mode block must decode cleanly.");
    require_true(img1_3c.bgra[0] == 127u && img1_3c.bgra[1] == 127u && img1_3c.bgra[2] == 127u && img1_3c.bgra[3] == 255u,
        "DXT1 c0<=c1 index 2 must decode to exact midpoint (127,127,127,255).");
    require_true(img1_3c.bgra[4] == 0u && img1_3c.bgra[5] == 0u && img1_3c.bgra[6] == 0u && img1_3c.bgra[7] == 0u,
        "DXT1 c0<=c1 index 3 must decode to transparent black (0,0,0,0).");

    // LZ4-compressed 4x4 DXT5 solid green (RGB565 0x07E0) with alpha=0x80.
    std::vector<uint8_t> dxt5 = make_dds_header(4, 4, "DXT5");
    // Raw 16-byte DXT5 block encoded as a single LZ4 literal-only sequence: token 0xF0 + extra 1 = 16 literals.
    const uint8_t lz4_dxt5[] = {
        0xF0, 0x01,
        0x80, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xE0, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    // Note: 128 + 18 = 146 > 144, so test with 8x4 DXT5 (orig=128+32=160) using LZ4 match copy for second block.
    std::vector<uint8_t> dxt5_8x4 = make_dds_header(8, 4, "DXT5");
    const uint8_t lz4_8x4[] = {
        0xFC, 0x01, // 16 literals, match_len = 12 + 4 = 16
        0x80, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xE0, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x10, 0x00  // offset 16 -> duplicates the 16-byte block
    };
    dxt5_8x4.insert(dxt5_8x4.end(), lz4_8x4, lz4_8x4 + sizeof(lz4_8x4));
    nax::flow::DecodedArtImage img5{};
    require_true(nax::flow::decode_dds_bgra(dxt5_8x4.data(), dxt5_8x4.size(), 128u + 32u, img5),
        "LZ4-compressed 8x4 DXT5 must decompress and decode cleanly.");
    require_true(img5.valid() && img5.width == 8u && img5.height == 4u, "DXT5 dimensions mismatch.");
    require_true(img5.bgra[0] == 0u && img5.bgra[1] == 255u && img5.bgra[2] == 0u && img5.bgra[3] == 0x80u,
        "DXT5 decoded green/alpha pixel mismatch.");

    // Malformed / unsupported FourCC must fail cleanly.
    std::vector<uint8_t> bad_dds = make_dds_header(4, 4, "BC7 ");
    nax::flow::DecodedArtImage bad_img{};
    require_true(!nax::flow::decode_dds_bgra(bad_dds.data(), bad_dds.size(), static_cast<uint32_t>(bad_dds.size()), bad_img),
        "Unsupported DDS FourCC must fail cleanly.");
}

void area_landmark_selection_lore_sanitization_and_artwork_cover_config_round_trip() {
    require_true(!nax::flow::is_valid_world_coord(0.0f, 0.0f, 0.0f), "Origin (0,0,0) must be treated as invalid coord.");
    require_true(nax::flow::is_valid_world_coord(12500.0f, 400.0f, -8200.0f), "Valid Pywel coord must pass.");

    std::vector<nax::flow::AreaArtworkLandmark> lms{
        {1000.0f, 100.0f, 1000.0f, false, "cd_knowledgeimage_knowledge_node_hernand", L"Hernand", L"A bustling town."},
        {-5000.0f, 200.0f, 8000.0f, false, "cd_knowledgeimage_knowledge_node_pailune", L"Pailune", L"A northern bastion."},
        {-4800.0f, 80000.0f, 7900.0f, true, "cd_knowledgeimage_knowledge_node_abyssone_0002", L"Abyss Sky Island", L"Floating above."},
    };
    const auto* nearest = nax::flow::find_nearest_area_landmark(lms, -4800.0f, 250.0f, 7900.0f);
    require_true(nearest != nullptr && nearest->title == L"Pailune",
        "Nearest landmark must select ground Pailune and ignore overhead sky-island abyssone node.");

    const std::wstring clean = nax::flow::sanitize_lore_text(L"  First line<br/><color=#fff>Second</color>   line\r\n");
    require_true(clean == L"First line Second line", "Lore tag sanitization mismatch.");

    auto cfg = nax::flow::default_config();
    require_true(cfg.loading_artwork_cover, "LoadingArtworkCover should default to enabled.");
    nax::flow::parse_config_string("[LoadingUI]\r\nLoadingArtworkCover=0\r\nShowLoadingCover=1\r\n", cfg);
    require_true(!cfg.loading_artwork_cover && cfg.show_loading_cover, "Parsed LoadingUI flags mismatch.");
    const std::string ser = nax::flow::serialize_config(cfg);
    require_true(ser.find("LoadingArtworkCover=0") != std::string::npos, "Serialized INI missing LoadingArtworkCover=0.");
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--write-default-ini") {
        const std::wstring out_path = widen_utf8(argv[2]);
        const auto cfg = nax::flow::default_config();
        if (!nax::flow::save_config_file_atomic(out_path, cfg)) {
            std::fprintf(stderr, "Failed to write default INI.\n");
            return 1;
        }
        return 0;
    }

    run_test("default_config_uses_safe_disjoint_hotkeys_and_bounds", &default_config_uses_safe_disjoint_hotkeys_and_bounds);
    run_test("parse_and_serialize_round_trip_with_bom_and_clamping", &parse_and_serialize_round_trip_with_bom_and_clamping);
    run_test("unsafe_hotkeys_rejected_and_atomic_save_round_trips", &unsafe_hotkeys_rejected_and_atomic_save_round_trips);
    run_test("task_workers_auto_and_explicit_clamping_respects_cpu_count", &task_workers_auto_and_explicit_clamping_respects_cpu_count);
    run_test("streaming_budget_scaling_prevents_overflow_and_handles_non_positive", &streaming_budget_scaling_prevents_overflow_and_handles_non_positive);
    run_test("loading_boost_state_machine_applies_and_always_restores", &loading_boost_state_machine_applies_and_always_restores);
    run_test("skip_phase_waits_and_stage_profiler_track_exact_stages", &skip_phase_waits_and_stage_profiler_track_exact_stages);
    run_test("pass1_terrain_skip_and_pass_wrap_strictly_guard_pass2_and_fast_travel", &pass1_terrain_skip_and_pass_wrap_strictly_guard_pass2_and_fast_travel);
    run_test("fast_loading_sequence_predicate_gates_on_stage22_pso_actors_and_handle", &fast_loading_sequence_predicate_gates_on_stage22_pso_actors_and_handle);
    run_test("multi_key_modifier_hotkeys_parse_format_reject_unsafe_and_match_exact_edges", &multi_key_modifier_hotkeys_parse_format_reject_unsafe_and_match_exact_edges);
    run_test("dialogue_fast_forward_gating_and_config_round_trip_restore_outside_dialogues", &dialogue_fast_forward_gating_and_config_round_trip_restore_outside_dialogues);
    run_test("paz_pamt_parser_decodes_trie_and_rejects_truncated_buffers", &paz_pamt_parser_decodes_trie_and_rejects_truncated_buffers);
    run_test("lz4_block_decompressor_handles_literals_rle_matches_and_rejects_corrupt_input", &lz4_block_decompressor_handles_literals_rle_matches_and_rejects_corrupt_input);
    run_test("dds_dxt1_and_dxt5_decoder_handles_raw_lz4_and_rejects_malformed_headers", &dds_dxt1_and_dxt5_decoder_handles_raw_lz4_and_rejects_malformed_headers);
    run_test("area_landmark_selection_lore_sanitization_and_artwork_cover_config_round_trip", &area_landmark_selection_lore_sanitization_and_artwork_cover_config_round_trip);

    std::printf("Nax-Flow unit tests: %d passed, %d failed.\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
