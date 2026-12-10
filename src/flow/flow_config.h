#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace nax::flow {

inline constexpr const char* kFlowVersionA = "v1.6.1";
inline constexpr const wchar_t* kFlowVersionW = L"v1.6.1";

enum class UiLanguage : uint8_t {
    English = 0,
    German = 1,
};

enum class ConfigLoadStatus {
    Loaded,
    Created,
    IoError,
};

// Default hotkey disjoint from Nax-AutoLoot (Insert, F7..F11), Nax-QuestHelper (F5, F6),
// Nax-HDRFix (F3, F4), Nax-SpouseJobs (None), and Steam (F12).
constexpr uint32_t kDefaultHotkeyMenu = 0x71;    // F2
constexpr uint32_t kDefaultHotkeyToggle = 0;     // None

constexpr int kTaskWorkersEngineDefault = -1;
constexpr int kTaskWorkersAuto = 0;
constexpr int kMinExplicitTaskWorkers = 1;
constexpr int kMaxExplicitTaskWorkers = 12;

constexpr int kMinStreamingBudgetScale = 1;
constexpr int kMaxStreamingBudgetScale = 64;
constexpr int kDefaultStreamingBudgetScale = 16;

constexpr int kMinLoadingSequenceSpeed = 1;
constexpr int kMaxLoadingSequenceSpeed = 40;
constexpr int kDefaultLoadingSequenceSpeed = 20;

constexpr int kMinDialogueFastForwardSpeed = 2;
constexpr int kMaxDialogueFastForwardSpeed = 20;
constexpr int kDefaultDialogueFastForwardSpeed = 8;

constexpr uint32_t kMinPrewarmCapMb = 32;
constexpr uint32_t kMaxPrewarmCapMb = 2048;
constexpr uint32_t kDefaultPrewarmCapMb = 512;

constexpr uint8_t kMinOverlayOpacity = 160;
constexpr uint8_t kMaxOverlayOpacity = 255;

struct FlowConfig {
    UiLanguage language = UiLanguage::English;
    bool enabled = true;

    // [Startup]
    bool skip_startup_cinematics = true;
    bool hide_launcher_splash = true;
    bool asset_prewarm = true;
    uint32_t asset_prewarm_cap_mb = kDefaultPrewarmCapMb;
    int task_workers = kTaskWorkersAuto; // -1 = engine default, 0 = auto (half logical CPUs on 12+ threads, 6..12), 1..12 = explicit

    // [LoadingBoosts]
    bool skip_phase_waits = true;
    bool fast_loading_sequence = true;
    int loading_sequence_speed = kDefaultLoadingSequenceSpeed;
    bool skip_pass1_terrain_wait = false;
    bool fast_pso_hold = true;
    bool boost_streaming_budgets = true;
    int streaming_budget_scale = kDefaultStreamingBudgetScale;
    bool actor_login_per_frame = true;

    // [Dialogue]
    bool fast_dialogue_forward = true;
    int dialogue_fast_forward_speed = kDefaultDialogueFastForwardSpeed;

    // [LoadingUI]
    bool loading_artwork_cover = true;
    bool show_loading_cover = false;
    bool ready_sound = true;
    bool flash_when_ready = false;

    // [Diagnostics]
    bool probe_resource_loader = true;
    bool debug_logging = false;

    // [Overlay]
    bool audio_feedback = true;
    uint8_t overlay_opacity = 242;

    // [Hotkeys]
    uint32_t hotkey_menu = kDefaultHotkeyMenu;
    uint32_t hotkey_toggle = kDefaultHotkeyToggle;
};

FlowConfig default_config() noexcept;
void clamp_config(FlowConfig& cfg) noexcept;

bool is_safe_hotkey_vk(uint32_t vk) noexcept;
std::string hotkey_name(uint32_t vk);
std::wstring hotkey_name_w(uint32_t vk);
bool parse_hotkey_value(std::string_view raw, uint32_t& out_vk) noexcept;

const char* language_code(UiLanguage lang) noexcept;
bool parse_language_value(std::string_view raw, UiLanguage& out_lang) noexcept;

std::string format_task_workers(int value);
bool parse_task_workers(std::string_view raw, int& out_value) noexcept;

void parse_config_string(std::string_view content, FlowConfig& cfg);
std::string serialize_config(const FlowConfig& cfg);

ConfigLoadStatus load_or_create_config_file(const std::wstring& path, FlowConfig& out_cfg);
bool reload_config_file(const std::wstring& path, FlowConfig& out_cfg);
bool save_config_file_atomic(const std::wstring& path, const FlowConfig& cfg);

} // namespace nax::flow
