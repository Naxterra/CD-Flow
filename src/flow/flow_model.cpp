#include "flow_model.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nax::flow {

int resolve_effective_task_workers(int cfg_task_workers, uint32_t logical_cpus) noexcept {
    if (cfg_task_workers <= kTaskWorkersEngineDefault) {
        return 0;
    }
    if (logical_cpus < 4u) {
        return 0;
    }
    const int safe_cpu_cap = static_cast<int>(std::min<uint32_t>(
        static_cast<uint32_t>(kMaxExplicitTaskWorkers),
        logical_cpus - 2u));
    if (safe_cpu_cap < kMinExplicitTaskWorkers) {
        return 0;
    }
    if (cfg_task_workers == kTaskWorkersAuto) {
        if (logical_cpus < 12u) {
            return 0;
        }
        return std::clamp(static_cast<int>(logical_cpus / 2u), 6, safe_cpu_cap);
    }
    return std::clamp(cfg_task_workers, kMinExplicitTaskWorkers, safe_cpu_cap);
}

int32_t compute_scaled_budget(int32_t original_value, int scale) noexcept {
    if (original_value <= 0 || scale <= 1) {
        return original_value;
    }
    const int clamped_scale = std::clamp(scale, kMinStreamingBudgetScale, kMaxStreamingBudgetScale);
    const int64_t scaled = static_cast<int64_t>(original_value) * static_cast<int64_t>(clamped_scale);
    constexpr int64_t kMaxSafe = static_cast<int64_t>(std::numeric_limits<int32_t>::max());
    return static_cast<int32_t>(std::min(scaled, kMaxSafe));
}

int32_t compute_scaled_batch_cap(int32_t original_value, int scale, int32_t max_cap) noexcept {
    if (original_value <= 0 || scale <= 1 || max_cap <= original_value) {
        return original_value;
    }
    const int clamped_scale = std::clamp(scale, kMinStreamingBudgetScale, kMaxStreamingBudgetScale);
    const int64_t scaled = static_cast<int64_t>(original_value) * static_cast<int64_t>(clamped_scale);
    return static_cast<int32_t>(std::min<int64_t>(scaled, static_cast<int64_t>(max_cap)));
}

bool is_engine_loading_state(uint8_t state, uint8_t terminal_state) noexcept {
    const uint8_t term = (terminal_state >= 2u) ? terminal_state : kDefaultTerminalLoadingState;
    return state >= 1u && state < term;
}

uint8_t required_loading_sequence_phase(uint8_t stage) noexcept {
    // Only skip the post-load Stage 21 sequence wait (phase 3), which runs after Stages 13..20
    // have finished streaming terrain, collision, textures, and actors. Stage 4 (phase 1) and
    // Stage 10 (phase 2) gate scene flush and terrain streaming-origin relocation; skipping them
    // tears down terrain textures while the 3D loading sequence is still visible on screen.
    if (stage == 21u) {
        return 3u;
    }
    return 0u;
}

bool should_skip_loading_phase_wait(uint8_t stage, int32_t seq_handle, uint8_t seq_phase) noexcept {
    if (seq_handle == -1) {
        return false;
    }
    const uint8_t req = required_loading_sequence_phase(stage);
    return req != 0u && seq_phase < req;
}

bool should_accelerate_loading_sequence(
    bool mod_enabled,
    bool feature_enabled,
    int speed_scale,
    uint8_t load_state,
    uint8_t terminal_state,
    int32_t seq_handle,
    uint8_t seq_phase,
    bool pso_ready,
    bool actors_ready) noexcept {
    if (!mod_enabled || !feature_enabled || speed_scale <= 1 ||
        !is_engine_loading_state(load_state, terminal_state) || seq_handle == -1) {
        return false;
    }
    // Stage 4 waits exclusively for seq_phase >= 1 and Stage 10 waits exclusively for seq_phase >= 2.
    // Accelerating Sequencer::_playSpeed lets the engine play through the sitting/standing/portal
    // transition legitimately and advance seq_phase itself without unloading visible terrain.
    if (load_state == 4u) {
        return seq_phase < 1u;
    }
    if (load_state == 10u) {
        return seq_phase < 2u;
    }
    if (load_state == 22u) {
        return pso_ready && actors_ready;
    }
    return false;
}

bool should_apply_dialogue_fast_forward(
    bool mod_enabled,
    bool feature_enabled,
    int speed_scale,
    bool world_entered,
    bool in_loading,
    uint8_t ui_phase,
    bool ff_hold_active) noexcept {
    if (!mod_enabled || !feature_enabled || speed_scale < kMinDialogueFastForwardSpeed || !world_entered || in_loading) {
        return false;
    }
    // Always restore vanilla speed in Pause, Settings, or Map menus (0x0D, 0x10) even if the hold flag is set,
    // so saving in-game options can never persist the modded fast-forward multiplier.
    if (ui_phase == 0x0Du || ui_phase == 0x10u) {
        return false;
    }
    const bool in_dialogue_or_cutscene_phase = (ui_phase == 0x02u || ui_phase == 0x04u || ui_phase == 0x05u);
    return ff_hold_active || in_dialogue_or_cutscene_phase;
}

bool should_arm_pass1_terrain_skip(
    bool mod_enabled,
    bool feature_enabled,
    bool in_load,
    bool world_entered,
    uint32_t completed_loads,
    uint32_t load_pass,
    uint8_t max_stage_seen_in_load,
    bool has_map_id,
    uint32_t map_id) noexcept {
    return mod_enabled &&
           feature_enabled &&
           in_load &&
           !world_entered &&
           completed_loads == 1u &&
           load_pass == 1u &&
           max_stage_seen_in_load < 17u &&
           has_map_id &&
           (map_id == 0u || map_id == 3u);
}

Pass1TerrainHookDecision evaluate_pass1_terrain_hook_call(
    bool armed,
    uint8_t arg_flag,
    uint8_t live_stage,
    uint8_t last_skipped_stage) noexcept {
    Pass1TerrainHookDecision out{};
    out.next_last_skipped_stage = last_skipped_stage;
    if (!armed) {
        return out;
    }
    if (live_stage >= 17u || (last_skipped_stage != 0u && live_stage < last_skipped_stage)) {
        out.disarm_hook = true;
        return out;
    }
    if (arg_flag != 0u) {
        return out;
    }
    if ((live_stage == 13u || live_stage == 16u) && live_stage > last_skipped_stage) {
        out.skip_call = true;
        out.next_last_skipped_stage = live_stage;
        // Stage 16 is the final terrain wait in Pass 1: self-disarm immediately so Pass 2 can never skip.
        if (live_stage == 16u) {
            out.disarm_hook = true;
        }
    }
    return out;
}

void LoadingStageProfiler::reset() noexcept {
    active_ = false;
    last_stage_ = 0;
    last_sample_ms_ = 0;
    stage_ms_.fill(0);
}

void LoadingStageProfiler::begin_load(uint8_t initial_stage, uint64_t now_ms) noexcept {
    stage_ms_.fill(0);
    active_ = true;
    last_stage_ = initial_stage;
    last_sample_ms_ = now_ms;
}

void LoadingStageProfiler::sample(uint8_t stage, uint64_t now_ms) noexcept {
    if (!active_) {
        begin_load(stage, now_ms);
        return;
    }
    if (now_ms >= last_sample_ms_ && last_stage_ < kMaxTrackedStages) {
        stage_ms_[last_stage_] += (now_ms - last_sample_ms_);
    }
    last_stage_ = stage;
    last_sample_ms_ = now_ms;
}

void LoadingStageProfiler::finish_load(uint64_t now_ms) noexcept {
    if (!active_) {
        return;
    }
    if (now_ms >= last_sample_ms_ && last_stage_ < kMaxTrackedStages) {
        stage_ms_[last_stage_] += (now_ms - last_sample_ms_);
    }
    active_ = false;
}

uint64_t LoadingStageProfiler::stage_duration_ms(uint8_t stage) const noexcept {
    return (stage < kMaxTrackedStages) ? stage_ms_[stage] : 0;
}

std::string LoadingStageProfiler::format_summary(uint64_t min_stage_ms) const {
    std::string out;
    for (size_t i = 0; i < kMaxTrackedStages; ++i) {
        if (stage_ms_[i] < min_stage_ms) {
            continue;
        }
        if (!out.empty()) {
            out += ' ';
        }
        out += "st";
        out += std::to_string(i);
        out += '=';
        out += std::to_string(stage_ms_[i]);
        out += "ms";
    }
    return out;
}

void LoadingBoostStateMachine::reset() noexcept {
    in_load_ = false;
    boost_applied_ = false;
    last_state_ = 0;
    max_stage_seen_in_load_ = 0;
    current_pass_ = 0;
    load_start_ms_ = 0;
    pass_start_ms_ = 0;
    last_duration_ms_ = 0;
    completed_loads_ = 0;
}

uint64_t LoadingBoostStateMachine::active_load_elapsed_ms(uint64_t now_ms) const noexcept {
    if (!in_load_ || now_ms < load_start_ms_) {
        return 0;
    }
    return now_ms - load_start_ms_;
}

LoadTickOutput LoadingBoostStateMachine::update(
    bool mod_enabled,
    bool any_boost_enabled,
    uint8_t loading_state,
    uint8_t terminal_state,
    uint64_t now_ms) noexcept {
    LoadTickOutput out{};
    const uint8_t prev_state = last_state_;
    last_state_ = loading_state;

    const bool now_loading = is_engine_loading_state(loading_state, terminal_state);

    if (now_loading && !in_load_) {
        in_load_ = true;
        load_start_ms_ = now_ms;
        pass_start_ms_ = now_ms;
        current_pass_ = 1u;
        max_stage_seen_in_load_ = loading_state;
        out.load_started = true;
    } else if (now_loading && in_load_) {
        if (prev_state >= 13u && loading_state < prev_state && (prev_state - loading_state) >= 4u) {
            out.pass_wrapped = true;
            out.completed_pass = current_pass_;
            out.completed_pass_duration_ms = (now_ms >= pass_start_ms_) ? (now_ms - pass_start_ms_) : 0;
            ++current_pass_;
            pass_start_ms_ = now_ms;
        }
        if (loading_state > max_stage_seen_in_load_) {
            max_stage_seen_in_load_ = loading_state;
        }
    } else if (!now_loading && in_load_) {
        in_load_ = false;
        const uint64_t dur = (now_ms >= load_start_ms_) ? (now_ms - load_start_ms_) : 0;
        last_duration_ms_ = dur;
        ++completed_loads_;
        out.load_finished = true;
        out.completed_pass = current_pass_;
        out.completed_pass_duration_ms = (now_ms >= pass_start_ms_) ? (now_ms - pass_start_ms_) : 0;
        out.finished_duration_ms = dur;
        current_pass_ = 0u;
        max_stage_seen_in_load_ = 0u;
    }

    if (in_load_) {
        out.active_elapsed_ms = active_load_elapsed_ms(now_ms);
    }

    const bool want_boost = mod_enabled && any_boost_enabled && in_load_;
    if (want_boost && !boost_applied_) {
        boost_applied_ = true;
        out.boost_action = BoostAction::Apply;
    } else if (!want_boost && boost_applied_) {
        boost_applied_ = false;
        out.boost_action = BoostAction::Restore;
    }

    return out;
}

bool is_valid_world_coord(float x, float y, float z) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
        return false;
    }
    constexpr float kMaxAbsCoord = 1.0e7f;
    if (std::fabs(x) > kMaxAbsCoord || std::fabs(y) > kMaxAbsCoord || std::fabs(z) > kMaxAbsCoord) {
        return false;
    }
    return (std::fabs(x) + std::fabs(y) + std::fabs(z)) > 1.0e-3f;
}

const AreaArtworkLandmark* find_nearest_area_landmark(
    const std::vector<AreaArtworkLandmark>& landmarks,
    float x,
    float y,
    float z) noexcept {
    if (landmarks.empty() || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
        return nullptr;
    }
    const AreaArtworkLandmark* best = nullptr;
    double best_d2 = std::numeric_limits<double>::max();
    for (const AreaArtworkLandmark& lm : landmarks) {
        if (lm.is_sky_island && std::fabs(static_cast<double>(lm.y) - static_cast<double>(y)) > 10000.0) {
            continue;
        }
        const double dx = static_cast<double>(lm.x) - static_cast<double>(x);
        const double dy = static_cast<double>(lm.y) - static_cast<double>(y);
        const double dz = static_cast<double>(lm.z) - static_cast<double>(z);
        const double d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = &lm;
        }
    }
    return best;
}

std::wstring sanitize_lore_text(const std::wstring& raw) {
    std::wstring out;
    out.reserve(raw.size());
    bool in_tag = false;
    bool last_space = true;
    for (size_t i = 0; i < raw.size(); ++i) {
        const wchar_t c = raw[i];
        if (c == L'<') {
            in_tag = true;
            if (!last_space) {
                out.push_back(L' ');
                last_space = true;
            }
            continue;
        }
        if (in_tag) {
            if (c == L'>') {
                in_tag = false;
            }
            continue;
        }
        if (c == L'\r' || c == L'\n' || c == L'\t' || c == L' ') {
            if (!last_space) {
                out.push_back(L' ');
                last_space = true;
            }
        } else {
            out.push_back(c);
            last_space = false;
        }
    }
    while (!out.empty() && out.back() == L' ') {
        out.pop_back();
    }
    return out;
}

} // namespace nax::flow
