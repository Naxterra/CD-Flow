#pragma once

#include "flow_config.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nax::flow {

inline constexpr uint8_t kDefaultTerminalLoadingState = 25;

// Compute the effective early worker thread pool override to apply before pool creation.
// Returns 0 when the engine's own sizing should be left untouched.
int resolve_effective_task_workers(int cfg_task_workers, uint32_t logical_cpus) noexcept;

// Overflow-safe streaming budget multiplier. Returns original if <= 0 or scale <= 1.
int32_t compute_scaled_budget(int32_t original_value, int scale) noexcept;

// Overflow-safe per-frame texture upload batch cap multiplier (clamped to max_cap, never 0xFFFFFFFF).
int32_t compute_scaled_batch_cap(int32_t original_value, int scale, int32_t max_cap = 512) noexcept;

// Engine loading predicate verified at ClientPhase_LivePlay::Update (0xB93D80) and NaxAutoLoot:
// state in [1, terminal_state - 1] (1..24 for terminal=25) means a load screen is actively running.
bool is_engine_loading_state(uint8_t state, uint8_t terminal_state = kDefaultTerminalLoadingState) noexcept;

// Returns the minimum sequence phase required to clear a safe post-load LoadingManager animation wait (3 for stage 21, 0 otherwise).
uint8_t required_loading_sequence_phase(uint8_t stage) noexcept;

// Returns true when LoadingManager is waiting on a post-load animation sequence at stage 21
// (verified at 0x8C1BE2: seq_handle != -1 && seq_phase < 3).
bool should_skip_loading_phase_wait(uint8_t stage, int32_t seq_handle, uint8_t seq_phase) noexcept;

// Returns true when LoadingManager is waiting on its active loading sequence handle (seq_handle != -1):
// at stage 4 (seq_phase < 1), stage 10 (seq_phase < 2), or stage 22 (zero pending PSOs and zero blocking actors).
bool should_accelerate_loading_sequence(
    bool mod_enabled,
    bool feature_enabled,
    int speed_scale,
    uint8_t load_state,
    uint8_t terminal_state,
    int32_t seq_handle,
    uint8_t seq_phase,
    bool pso_ready,
    bool actors_ready) noexcept;

// Returns true when GameOption::_cutSceneFastForwardSpeed should hold the boosted fast-forward multiplier:
// active only in-world outside loading screens during dialogue/cutscene UI phases (0x02, 0x04, 0x05) or while
// the player is actively holding the native Fast-Forward key. Restores the exact vanilla value in gameplay and menus.
bool should_apply_dialogue_fast_forward(
    bool mod_enabled,
    bool feature_enabled,
    int speed_scale,
    bool world_entered,
    bool in_loading,
    uint8_t ui_phase,
    bool ff_hold_active) noexcept;

// Supervisor-side arming gate for the Pass 1 terrain-wait hook (active only during Pass 1 of the initial save load
// on the void transition map map_id == 0 before stage 17 is reached).
bool should_arm_pass1_terrain_skip(
    bool mod_enabled,
    bool feature_enabled,
    bool in_load,
    bool world_entered,
    uint32_t completed_loads,
    uint32_t load_pass,
    uint8_t max_stage_seen_in_load,
    bool has_map_id,
    uint32_t map_id) noexcept;

// Pure per-call decision executed inside the cloned terrain_ready_hook.
// Self-disarms immediately on stage >= 17, backward stage wrap, or after stage 16 is skipped once so Pass 2 can never skip.
struct Pass1TerrainHookDecision {
    bool skip_call = false;
    bool disarm_hook = false;
    uint8_t next_last_skipped_stage = 0;
};

Pass1TerrainHookDecision evaluate_pass1_terrain_hook_call(
    bool armed,
    uint8_t arg_flag,
    uint8_t live_stage,
    uint8_t last_skipped_stage) noexcept;

// Tracks per-stage elapsed time during a single load screen for concise diagnostic logging.
class LoadingStageProfiler {
public:
    static constexpr size_t kMaxTrackedStages = 32;

    void reset() noexcept;
    void begin_load(uint8_t initial_stage, uint64_t now_ms) noexcept;
    void sample(uint8_t stage, uint64_t now_ms) noexcept;
    void finish_load(uint64_t now_ms) noexcept;

    uint64_t stage_duration_ms(uint8_t stage) const noexcept;
    std::string format_summary(uint64_t min_stage_ms = 50) const;

private:
    bool active_ = false;
    uint8_t last_stage_ = 0;
    uint64_t last_sample_ms_ = 0;
    std::array<uint64_t, kMaxTrackedStages> stage_ms_{};
};

enum class BoostAction : uint8_t {
    None = 0,
    Apply,
    Restore,
};

struct LoadTickOutput {
    BoostAction boost_action = BoostAction::None;
    bool load_started = false;
    bool load_finished = false;
    bool pass_wrapped = false;
    uint32_t completed_pass = 0;
    uint64_t completed_pass_duration_ms = 0;
    uint64_t finished_duration_ms = 0;
    uint64_t active_elapsed_ms = 0;
};

class LoadingBoostStateMachine {
public:
    void reset() noexcept;

    LoadTickOutput update(
        bool mod_enabled,
        bool any_boost_enabled,
        uint8_t loading_state,
        uint8_t terminal_state,
        uint64_t now_ms) noexcept;

    bool is_loading() const noexcept { return in_load_; }
    bool is_boost_applied() const noexcept { return boost_applied_; }
    uint32_t completed_loads() const noexcept { return completed_loads_; }
    uint32_t current_pass() const noexcept { return current_pass_; }
    uint8_t max_stage_seen_in_load() const noexcept { return max_stage_seen_in_load_; }
    uint64_t last_load_duration_ms() const noexcept { return last_duration_ms_; }
    uint64_t active_load_elapsed_ms(uint64_t now_ms) const noexcept;
    uint8_t last_loading_state() const noexcept { return last_state_; }

private:
    bool in_load_ = false;
    bool boost_applied_ = false;
    uint8_t last_state_ = 0;
    uint8_t max_stage_seen_in_load_ = 0;
    uint32_t current_pass_ = 0;
    uint64_t load_start_ms_ = 0;
    uint64_t pass_start_ms_ = 0;
    uint64_t last_duration_ms_ = 0;
    uint32_t completed_loads_ = 0;
};

struct AreaArtworkLandmark {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool is_sky_island = false;
    std::string art_key;
    std::wstring title;
    std::wstring desc;
};

// Returns true when world coordinates are finite, non-zero, and within plausible Pywel bounds.
bool is_valid_world_coord(float x, float y, float z) noexcept;

// Finds the closest AreaArtworkLandmark by 3D (x, y, z) distance (filtering out sky-island nodes
// when the target altitude is far below them), or nullptr if landmarks is empty.
const AreaArtworkLandmark* find_nearest_area_landmark(
    const std::vector<AreaArtworkLandmark>& landmarks,
    float x,
    float y,
    float z) noexcept;

// Strips simple UI markup tags (such as <br/> or <color=...>) and collapses excess whitespace for overlay display.
std::wstring sanitize_lore_text(const std::wstring& raw);

struct FlowDiagnostics {
    bool symbols_ready = false;
    uint32_t resolved_symbols = 0;
    uint32_t total_symbols = 0;

    int applied_task_workers = 0;
    bool task_workers_written = false;
    uint32_t logical_cpus = 0;

    bool prewarm_running = false;
    bool prewarm_done = false;
    uint32_t prewarm_files = 0;
    uint64_t prewarm_bytes = 0;
    uint64_t prewarm_ms = 0;

    bool splash_hidden = false;
    bool mfplat_proxy_active = false;
    uint32_t skipped_startup_videos = 0;
    uint64_t skipped_video_bytes = 0;
    bool seq_wait_offsets_verified = false;
    uint32_t phase_waits_skipped = 0;
    bool seq_speed_offsets_verified = false;
    uint32_t loading_sequences_accelerated = 0;
    bool terrain_vtable_hooked = false;
    uint32_t pass1_terrain_skips = 0;
    bool pso_hold_resolved = false;
    bool dialogue_ff_verified = false;
    bool dialogue_ff_applied = false;
    float dialogue_ff_vanilla_speed = 0.0f;

    bool in_loading = false;
    bool boosts_active = false;
    uint8_t loading_state = 0;
    uint8_t terminal_state = kDefaultTerminalLoadingState;
    uint64_t active_load_ms = 0;
    uint64_t last_load_ms = 0;
    uint32_t total_loads = 0;

    bool resource_loader_probed = false;
    bool resource_loader_found = false;
    uint32_t resource_loader_offset = 0;
    uint32_t resource_loader_workers = 0;

    std::string loading_art_key;
    std::wstring loading_area_title;
    std::wstring loading_area_desc;
    uint32_t art_index_count = 0;
    uint32_t area_landmark_count = 0;
};

} // namespace nax::flow
