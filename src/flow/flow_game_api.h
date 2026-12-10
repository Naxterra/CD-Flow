#pragma once

#include "flow_config.h"
#include "flow_model.h"
#include "flow_paz_art.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace nax::flow {

struct ResolvedFlowSymbols {
    uintptr_t module_base = 0;
    uint32_t image_size = 0;
    uintptr_t code_base = 0;
    size_t code_size = 0;

    void** g_game_client = nullptr;
    void** g_client_net = nullptr;

    int32_t* g_task_worker_override = nullptr;
    uint8_t* g_actor_login_per_frame = nullptr;

    uint8_t* g_static_mesh_budget_enable = nullptr;
    int32_t* g_static_mesh_budget = nullptr;
    uint8_t* g_texture_budget_enable = nullptr;
    int32_t* g_texture_budget = nullptr;
    int32_t* g_texture_batch_cap_a = nullptr;
    int32_t* g_texture_batch_cap_b = nullptr;
    int32_t* g_actor_budget_a = nullptr;
    int32_t* g_actor_budget_b = nullptr;

    uint32_t loading_state_offset = 0x254;
    uint32_t loading_dest_pos_offset = 0x248;
    uint32_t loading_flags_offset = 0x259;
    uint32_t loading_mode_offset = 0xD3;
    uint32_t loading_map_id_offset = 0x220;
    uint32_t loading_pso_mgr_offset = 0x218;
    uint32_t loading_blocking_actors_offset = 0x130;
    uint32_t loading_sync_holder_offset = 0x1B8;
    uint8_t loading_terminal_state = kDefaultTerminalLoadingState;
    bool loading_layout_verified = false;
    uint32_t seq_id_offset = 0x26C;
    uint32_t seq_phase_offset = 0x268;
    bool seq_wait_offsets_verified = false;

    uint32_t seq_mgr_offset = 0x1F0;
    uint32_t seq_active_count_offset = 0x60;
    uint32_t seq_active_ptr_offset = 0x58;
    uint32_t seq_is_active_offset = 0x1F1;
    uint32_t seq_handle_offset = 0x1F8;
    uint32_t seq_play_speed_offset = 0x1EC;
    bool seq_speed_offsets_verified = false;

    uint32_t client_inst_offset = 0x20;
    uint32_t cinema_ff_active_offset = 0x10B4;
    uint32_t opt_mgr_offset = 0x12B8;
    uint32_t opt_holder_voff = 0xC0;
    uint32_t opt_wrap_offset = 0x68;
    uint32_t game_opt_offset = 0x78;
    uint32_t cinema_ff_speed_offset = 0x6D0;
    float* g_cinema_ff_override_speed = nullptr;
    bool dialogue_ff_verified = false;

    float* g_stage22_pso_hold_sec = nullptr;
    uint32_t terrain_mgr_offset = 0x188;
    uint32_t terrain_ready_voff = 0x288;
    bool terrain_vcall_verified = false;

    uintptr_t resource_loader_vftable = 0;

    void** g_l10n_mgr = nullptr;
    void** g_knowledge_info_mgr = nullptr;
    void** g_node_info_mgr = nullptr;

    uint32_t resolved_core_count = 0;
    uint32_t total_core_count = 14;

    bool can_read_loading_state() const noexcept {
        return g_game_client != nullptr && loading_layout_verified;
    }
};

struct SavedBoostSnapshot {
    bool active = false;
    bool applied_boost_streaming = false;
    int applied_streaming_scale = 1;
    bool applied_actor_login = false;
    bool applied_fast_pso_hold = false;

    bool actor_login_saved = false;
    uint8_t orig_actor_login = 0;

    bool pso_hold_saved = false;
    float orig_pso_hold = 2.0f;

    bool static_mesh_saved = false;
    uint8_t orig_static_mesh_enable = 0;
    int32_t orig_static_mesh_budget = 0;

    bool texture_saved = false;
    uint8_t orig_texture_enable = 0;
    int32_t orig_texture_budget = 0;

    bool texture_batch_a_saved = false;
    int32_t orig_texture_batch_a = 0;

    bool texture_batch_b_saved = false;
    int32_t orig_texture_batch_b = 0;

    bool actor_budget_a_saved = false;
    int32_t orig_actor_budget_a = 0;

    bool actor_budget_b_saved = false;
    int32_t orig_actor_budget_b = 0;
};

class FlowBridge {
public:
    bool initialize(const FlowConfig& initial_cfg, const std::wstring& game_root_dir);
    void shutdown();

    // Called periodically on the background supervisor thread (every ~25 ms).
    void tick(const FlowConfig& cfg, uint64_t now_ms, bool& out_load_finished_event);

    // Ensure all temporary loading-screen boosts are unconditionally restored.
    void restore_all_boosts();

    // Find the game's primary visible top-level window (never caches a destroyed HWND).
    HWND find_game_window() const noexcept;

    bool is_loading_active() const noexcept { return load_sm_.is_loading(); }

    FlowDiagnostics get_diagnostics() const noexcept;
    const ResolvedFlowSymbols& symbols() const noexcept { return syms_; }
    PazArtArchive& art_archive() noexcept { return art_archive_; }

private:
    bool resolve_symbols();
    void try_apply_task_workers_early(const FlowConfig& cfg);
    void apply_loading_boosts(const FlowConfig& cfg);
    void hide_splash_windows_if_needed(const FlowConfig& cfg);
    void probe_resource_loader_once(const FlowConfig& cfg);
    void sync_dialogue_fast_forward(const FlowConfig& cfg, bool world_entered, uint8_t ui_phase);
    void restore_dialogue_fast_forward_locked() noexcept;

    bool read_engine_state(
        uint8_t& out_loading_state,
        bool& out_world_entered,
        uint8_t& out_ui_phase) const noexcept;

    void reconcile_active_boosts(const FlowConfig& cfg);
    void ensure_terrain_vtable_hooked(const FlowConfig& cfg);
    void sync_mfplat_startup_skip(const FlowConfig& cfg, bool disarm_permanently);
    void ensure_area_landmarks_cached();
    void update_active_loading_area(const FlowConfig& cfg, bool world_entered, uint64_t now_ms);

    static DWORD WINAPI prewarm_thread_proc(LPVOID param);
    void run_asset_prewarm();

    ResolvedFlowSymbols syms_{};
    SavedBoostSnapshot saved_{};
    LoadingBoostStateMachine load_sm_{};
    LoadingStageProfiler stage_profiler_{};
    LoadingStageProfiler pass_profiler_{};

    std::wstring game_root_dir_;
    uint32_t logical_cpus_ = 0;
    int applied_task_workers_ = 0;
    bool task_workers_written_ = false;
    bool splash_hidden_ = false;
    bool resource_loader_probed_ = false;
    bool resource_loader_found_ = false;
    uint32_t resource_loader_offset_ = 0;
    uint32_t resource_loader_workers_ = 0;
    uint8_t last_logged_ui_phase_ = 0xFF;
    uint32_t ui_phase_log_count_ = 0;
    uint32_t phase_waits_skipped_ = 0;
    uint32_t loading_sequences_accelerated_ = 0;
    int32_t boosted_seq_handle_ = -1;
    float boosted_seq_orig_speed_ = 1.0f;
    int32_t last_logged_boosted_seq_handle_ = -1;
    uint8_t last_logged_boosted_seq_stage_ = 0;
    bool mfplat_disarmed_for_session_ = false;
    uint32_t last_logged_skipped_videos_ = 0;
    uint32_t last_logged_pass1_skips_ = 0;
    uint64_t stage13_start_ms_ = 0;
    bool stage13_diag_logged_ = false;
    uint64_t stage22_start_ms_ = 0;
    bool stage22_diag_logged_ = false;
    bool dialogue_ff_applied_ = false;
    float* dialogue_ff_speed_ptr_ = nullptr;
    float dialogue_ff_orig_speed_ = 0.0f;
    float dialogue_ff_applied_speed_ = 0.0f;
    bool dialogue_ff_override_saved_ = false;
    float dialogue_ff_orig_override_ = 0.0f;
    bool dialogue_ff_init_logged_ = false;
    bool dialogue_ff_first_apply_logged_ = false;
    void* hooked_terrain_obj_ = nullptr;
    uintptr_t* hooked_terrain_vt_ = nullptr;
    bool terrain_conflict_warned_ = false;
    std::atomic<bool> terrain_vtable_hooked_{false};

    std::atomic<bool> stop_prewarm_{false};
    std::atomic<bool> prewarm_running_{false};
    std::atomic<bool> prewarm_done_{false};
    std::atomic<uint32_t> prewarm_files_{0};
    std::atomic<uint64_t> prewarm_bytes_{0};
    std::atomic<uint64_t> prewarm_ms_{0};
    uint32_t prewarm_cap_mb_ = kDefaultPrewarmCapMb;
    bool prewarm_disk_assets_ = true;
    HANDLE prewarm_thread_ = nullptr;

    PazArtArchive art_archive_{};
    bool area_landmarks_loaded_ = false;
    uint64_t last_landmark_build_attempt_ms_ = 0;
    uint64_t last_area_poll_ms_ = 0;
    bool has_last_player_pos_ = false;
    float last_player_x_ = 0.0f;
    float last_player_y_ = 0.0f;
    float last_player_z_ = 0.0f;
    std::vector<AreaArtworkLandmark> area_landmarks_;
    std::string active_loading_art_key_;
    std::wstring active_loading_area_title_;
    std::wstring active_loading_area_desc_;

    mutable std::mutex boost_mu_;
};

} // namespace nax::flow
