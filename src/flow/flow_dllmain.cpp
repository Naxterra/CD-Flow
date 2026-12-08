#include "flow_config.h"
#include "flow_game_api.h"
#include "flow_overlay.h"

#include "../common/hotkey_chord.h"
#include "../common/logger.h"
#include "../common/ui_sound.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cwctype>
#include <string>
#include <vector>

namespace {

HMODULE g_self_module = nullptr;
std::atomic<bool> g_stop_requested{false};

std::wstring g_ini_path;
FILETIME g_ini_mtime{};
nax::flow::FlowConfig g_cfg{};
nax::flow::FlowBridge g_bridge{};
nax::flow::FlowOverlay g_overlay{};

bool g_prev_menu_down = false;
bool g_prev_toggle_down = false;
uint64_t g_last_reload_check_ms = 0;
uint64_t g_last_diag_push_ms = 0;

std::wstring to_lower_w(std::wstring s) {
    for (wchar_t& c : s) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return s;
}

std::wstring get_module_path(HMODULE mod) {
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        const DWORD len = GetModuleFileNameW(mod, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) return {};
        if (len < buf.size() - 1) return std::wstring(buf.data(), len);
        if (buf.size() >= 32768) return {};
        buf.resize(buf.size() * 2);
    }
}

std::wstring get_parent_dir(const std::wstring& path) {
    if (path.empty()) return L".";
    const size_t slash = path.find_last_of(L"\\/");
    return (slash != std::wstring::npos) ? path.substr(0, slash) : L".";
}

std::wstring locate_game_root_dir(const std::wstring& mod_dir) {
    // Support both bin64\NaxFlow.asi and bin64\plugins\NaxFlow.asi layouts.
    std::wstring cur = get_parent_dir(mod_dir);
    for (int depth = 0; depth < 3; ++depth) {
        const std::wstring probe = cur + L"\\meta\\0.papgt";
        if (GetFileAttributesW(probe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return cur;
        }
        const std::wstring next = get_parent_dir(cur);
        if (next == cur) {
            break;
        }
        cur = next;
    }
    return get_parent_dir(mod_dir);
}

bool is_game_host_process() {
    const std::wstring exe = to_lower_w(get_module_path(nullptr));
    const size_t slash = exe.find_last_of(L"\\/");
    const std::wstring base = (slash != std::wstring::npos) ? exe.substr(slash + 1) : exe;
    return base == L"crimsondesert.exe";
}

bool get_file_mtime(const std::wstring& path, FILETIME& out_ft) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        return false;
    }
    out_ft = fad.ftLastWriteTime;
    return true;
}

bool is_current_process_foreground() noexcept {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

void sync_hotkeys_to_hw() noexcept {
    g_prev_menu_down = nax::hk::is_chord_vk_down_async(g_cfg.hotkey_menu);
    g_prev_toggle_down = nax::hk::is_chord_vk_down_async(g_cfg.hotkey_toggle);
}

bool consume_rising_edge(uint32_t chord, bool& prev_down) noexcept {
    return nax::hk::consume_chord_rising_edge_async(chord, prev_down);
}

void maybe_hot_reload(uint64_t now_ms) {
    if (g_overlay.has_pending_config_activity()) {
        return;
    }
    if (now_ms >= g_last_reload_check_ms && (now_ms - g_last_reload_check_ms) < 500u) {
        return;
    }
    g_last_reload_check_ms = now_ms;

    FILETIME ft{};
    if (!get_file_mtime(g_ini_path, ft)) {
        return;
    }
    if (ft.dwLowDateTime == g_ini_mtime.dwLowDateTime && ft.dwHighDateTime == g_ini_mtime.dwHighDateTime) {
        return;
    }

    nax::flow::FlowConfig reloaded = g_cfg;
    if (!nax::flow::reload_config_file(g_ini_path, reloaded)) {
        return;
    }
    g_ini_mtime = ft;
    g_cfg = reloaded;
    g_overlay.try_sync_external_config(g_cfg);
    if (!g_cfg.enabled) {
        g_bridge.restore_all_boosts();
    }
    sync_hotkeys_to_hw();
    nax::Logger::instance().info("Reloaded NaxFlow.ini (enabled=%d, streamBoost=%dx, dialogueFF=%dx).",
        g_cfg.enabled ? 1 : 0, g_cfg.streaming_budget_scale, g_cfg.dialogue_fast_forward_speed);
}

DWORD WINAPI worker_thread_proc(LPVOID) {
    const std::wstring mod_dir = get_parent_dir(get_module_path(g_self_module));
    const std::wstring game_root = locate_game_root_dir(mod_dir);
    g_ini_path = mod_dir + L"\\NaxFlow.ini";
    const std::wstring log_path = mod_dir + L"\\NaxFlow.log";

    nax::Logger::instance().init(log_path, "Nax-Flow");
    nax::Logger::instance().info("Nax-Flow %s starting up (zero-patch startup, transition, and dialogue accelerator).",
        nax::flow::kFlowVersionA);

    const auto status = nax::flow::load_or_create_config_file(g_ini_path, g_cfg);
    get_file_mtime(g_ini_path, g_ini_mtime);
    nax::Logger::instance().info(
        "Config %s: enabled=%d, skipCinematics=%d, skipPostLoadWait=%d, fastSeq=%d (%dx), dialogueFF=%d (%dx), skipPass1Terrain=%d, fastPsoHold=%d, preload=%d (%u MB), workerLimit=%s, streamBoost=%d (%dx), menuKey=%s",
        (status == nax::flow::ConfigLoadStatus::Created) ? "created" :
        (status == nax::flow::ConfigLoadStatus::Loaded ? "loaded" : "defaults (IO error)"),
        g_cfg.enabled ? 1 : 0,
        g_cfg.skip_startup_cinematics ? 1 : 0,
        g_cfg.skip_phase_waits ? 1 : 0,
        g_cfg.fast_loading_sequence ? 1 : 0,
        g_cfg.loading_sequence_speed,
        g_cfg.fast_dialogue_forward ? 1 : 0,
        g_cfg.dialogue_fast_forward_speed,
        g_cfg.skip_pass1_terrain_wait ? 1 : 0,
        g_cfg.fast_pso_hold ? 1 : 0,
        g_cfg.asset_prewarm ? 1 : 0,
        g_cfg.asset_prewarm_cap_mb,
        nax::flow::format_task_workers(g_cfg.task_workers).c_str(),
        g_cfg.boost_streaming_budgets ? 1 : 0,
        g_cfg.streaming_budget_scale,
        nax::flow::hotkey_name(g_cfg.hotkey_menu).c_str());

    // Initialize symbols, apply early worker thread limit, suppress splash, and launch archive preloading immediately.
    g_bridge.initialize(g_cfg, game_root);
    g_overlay.start(g_self_module, g_cfg, g_ini_path, &g_bridge.art_archive());
    sync_hotkeys_to_hw();

    bool pending_mtime_sync = false;
    bool prev_loading_active = false;
    while (!g_stop_requested.load(std::memory_order_acquire)) {
        const uint64_t now_ms = GetTickCount64();

        // Apply any config edits made inside the Dark-Mode overlay.
        nax::flow::FlowConfig ui_cfg{};
        if (g_overlay.consume_config_update(ui_cfg)) {
            g_cfg = ui_cfg;
            pending_mtime_sync = true;
            if (!g_cfg.enabled) {
                g_bridge.restore_all_boosts();
            }
            sync_hotkeys_to_hw();
        }
        if (pending_mtime_sync && !g_overlay.has_pending_config_activity()) {
            get_file_mtime(g_ini_path, g_ini_mtime);
            pending_mtime_sync = false;
        }

        maybe_hot_reload(now_ms);

        // Poll foreground-only hotkeys (never global RegisterHotKey).
        if (!g_overlay.has_pending_config_activity() && is_current_process_foreground()) {
            if (consume_rising_edge(g_cfg.hotkey_menu, g_prev_menu_down)) {
                const bool was_vis = g_overlay.is_visible();
                g_overlay.toggle_visibility();
                if (g_cfg.audio_feedback) {
                    nax::play_ui_sound_async(was_vis ? nax::UiSoundKind::MenuClose : nax::UiSoundKind::MenuOpen);
                }
            }
            if (g_cfg.hotkey_toggle != 0 && consume_rising_edge(g_cfg.hotkey_toggle, g_prev_toggle_down)) {
                g_cfg.enabled = !g_cfg.enabled;
                if (!g_cfg.enabled) {
                    g_bridge.restore_all_boosts();
                }
                nax::flow::save_config_file_atomic(g_ini_path, g_cfg);
                get_file_mtime(g_ini_path, g_ini_mtime);
                g_overlay.try_sync_external_config(g_cfg);
                const bool de = (g_cfg.language == nax::flow::UiLanguage::German);
                g_overlay.show_status_toast(
                    g_cfg.enabled
                        ? (de ? L"Nax-Flow: AKTIV" : L"Nax-Flow: ENABLED")
                        : (de ? L"Nax-Flow: PAUSIERT" : L"Nax-Flow: PAUSED"),
                    g_cfg.enabled);
                if (g_cfg.audio_feedback) {
                    nax::play_ui_sound_async(g_cfg.enabled ? nax::UiSoundKind::ToggleOn : nax::UiSoundKind::ToggleOff);
                }
            }
        } else {
            sync_hotkeys_to_hw();
        }

        bool load_finished = false;
        g_bridge.tick(g_cfg, now_ms, load_finished);

        if (load_finished && g_cfg.enabled) {
            if (g_cfg.ready_sound) {
                nax::play_ui_sound_async(nax::UiSoundKind::ActionSweep);
            }
            if (g_cfg.flash_when_ready && !is_current_process_foreground()) {
                HWND ghwnd = g_bridge.find_game_window();
                if (ghwnd) {
                    FLASHWINFO fwi{};
                    fwi.cbSize = sizeof(fwi);
                    fwi.hwnd = ghwnd;
                    fwi.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
                    fwi.uCount = 3;
                    FlashWindowEx(&fwi);
                }
            }
        }

        const bool now_loading_active = g_bridge.is_loading_active();
        const bool loading_edge = (now_loading_active != prev_loading_active);
        prev_loading_active = now_loading_active;

        if (loading_edge || (now_ms >= g_last_diag_push_ms && (now_ms - g_last_diag_push_ms) >= 120u)) {
            g_last_diag_push_ms = now_ms;
            g_overlay.update_diagnostics(g_bridge.get_diagnostics(), g_bridge.find_game_window());
            nax::Logger::instance().flush_if_dirty();
        }

        Sleep(g_bridge.is_loading_active() ? 10 : 25);
    }

    g_overlay.stop();
    g_bridge.shutdown();
    nax::Logger::instance().info("Nax-Flow shut down cleanly.");
    nax::Logger::instance().shutdown();
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        g_self_module = hModule;
        if (!is_game_host_process()) {
            return TRUE;
        }
        // Pin this module before spawning worker/UI/prewarm threads so FreeLibrary can never unmap active code.
        HMODULE pinned = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(hModule),
                &pinned)) {
            return TRUE;
        }
        HANDLE th = CreateThread(nullptr, 0, &worker_thread_proc, nullptr, 0, nullptr);
        if (th) {
            CloseHandle(th);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        (void)reserved;
        g_stop_requested.store(true, std::memory_order_release);
    }
    return TRUE;
}
