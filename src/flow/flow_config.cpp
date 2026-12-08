#include "flow_config.h"

#include "../common/hotkey_chord.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <sstream>

namespace nax::flow {

namespace {

std::string_view trim_sv(std::string_view s) noexcept {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.remove_prefix(1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.remove_suffix(1);
    }
    return s;
}

std::string to_lower_ascii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

bool parse_bool_sv(std::string_view raw, bool& out_val) noexcept {
    const std::string low = to_lower_ascii(trim_sv(raw));
    if (low == "1" || low == "true" || low == "yes" || low == "on") {
        out_val = true;
        return true;
    }
    if (low == "0" || low == "false" || low == "no" || low == "off") {
        out_val = false;
        return true;
    }
    return false;
}

bool parse_int_sv(std::string_view raw, int& out_val) noexcept {
    const std::string_view t = trim_sv(raw);
    if (t.empty()) {
        return false;
    }
    int parsed = 0;
    const auto [ptr, ec] = std::from_chars(t.data(), t.data() + t.size(), parsed);
    if (ec != std::errc{} || ptr != t.data() + t.size()) {
        return false;
    }
    out_val = parsed;
    return true;
}

bool parse_u32_sv(std::string_view raw, uint32_t& out_val) noexcept {
    const std::string_view t = trim_sv(raw);
    if (t.empty()) {
        return false;
    }
    int base = 10;
    std::string_view num = t;
    if (num.size() > 2 && num[0] == '0' && (num[1] == 'x' || num[1] == 'X')) {
        base = 16;
        num.remove_prefix(2);
    }
    uint32_t parsed = 0;
    const auto [ptr, ec] = std::from_chars(num.data(), num.data() + num.size(), parsed, base);
    if (ec != std::errc{} || ptr != num.data() + num.size()) {
        return false;
    }
    out_val = parsed;
    return true;
}

bool read_file_to_string(const std::wstring& path, std::string& out_content) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    if (in.bad()) {
        return false;
    }
    out_content = ss.str();
    return true;
}

} // namespace

FlowConfig default_config() noexcept {
    return FlowConfig{};
}

bool is_safe_hotkey_vk(uint32_t vk) noexcept {
    return nax::hk::is_safe_hotkey_chord(vk);
}

std::string hotkey_name(uint32_t vk) {
    return nax::hk::format_hotkey_chord(vk);
}

std::wstring hotkey_name_w(uint32_t vk) {
    return nax::hk::format_hotkey_chord_w(vk);
}

bool parse_hotkey_value(std::string_view raw, uint32_t& out_vk) noexcept {
    return nax::hk::parse_hotkey_chord(raw, out_vk);
}

const char* language_code(UiLanguage lang) noexcept {
    return (lang == UiLanguage::German) ? "de" : "en";
}

bool parse_language_value(std::string_view raw, UiLanguage& out_lang) noexcept {
    const std::string low = to_lower_ascii(trim_sv(raw));
    if (low == "en" || low == "eng" || low == "english") {
        out_lang = UiLanguage::English;
        return true;
    }
    if (low == "de" || low == "ger" || low == "deu" || low == "german" || low == "deutsch") {
        out_lang = UiLanguage::German;
        return true;
    }
    return false;
}

std::string format_task_workers(int value) {
    if (value <= kTaskWorkersEngineDefault) {
        return "default";
    }
    if (value == kTaskWorkersAuto) {
        return "auto";
    }
    return std::to_string(std::clamp(value, kMinExplicitTaskWorkers, kMaxExplicitTaskWorkers));
}

bool parse_task_workers(std::string_view raw, int& out_value) noexcept {
    const std::string low = to_lower_ascii(trim_sv(raw));
    if (low.empty()) {
        return false;
    }
    if (low == "auto") {
        out_value = kTaskWorkersAuto;
        return true;
    }
    if (low == "default" || low == "off" || low == "engine") {
        out_value = kTaskWorkersEngineDefault;
        return true;
    }
    int parsed = 0;
    if (!parse_int_sv(low, parsed)) {
        return false;
    }
    if (parsed < kTaskWorkersEngineDefault) {
        out_value = kTaskWorkersEngineDefault;
    } else if (parsed > kMaxExplicitTaskWorkers) {
        out_value = kMaxExplicitTaskWorkers;
    } else {
        out_value = parsed;
    }
    return true;
}

void clamp_config(FlowConfig& cfg) noexcept {
    if (cfg.language != UiLanguage::English && cfg.language != UiLanguage::German) {
        cfg.language = UiLanguage::English;
    }
    cfg.asset_prewarm_cap_mb = std::clamp(cfg.asset_prewarm_cap_mb, kMinPrewarmCapMb, kMaxPrewarmCapMb);
    if (cfg.task_workers < kTaskWorkersEngineDefault) {
        cfg.task_workers = kTaskWorkersEngineDefault;
    } else if (cfg.task_workers > kMaxExplicitTaskWorkers) {
        cfg.task_workers = kMaxExplicitTaskWorkers;
    }
    cfg.streaming_budget_scale = std::clamp(cfg.streaming_budget_scale, kMinStreamingBudgetScale, kMaxStreamingBudgetScale);
    cfg.loading_sequence_speed = std::clamp(cfg.loading_sequence_speed, kMinLoadingSequenceSpeed, kMaxLoadingSequenceSpeed);
    cfg.dialogue_fast_forward_speed = std::clamp(cfg.dialogue_fast_forward_speed, kMinDialogueFastForwardSpeed, kMaxDialogueFastForwardSpeed);
    cfg.overlay_opacity = std::clamp(cfg.overlay_opacity, kMinOverlayOpacity, kMaxOverlayOpacity);

    // ToggleMenu must never be unbound or unsafe.
    if (cfg.hotkey_menu == 0 || !is_safe_hotkey_vk(cfg.hotkey_menu)) {
        cfg.hotkey_menu = kDefaultHotkeyMenu;
    }
    if (!is_safe_hotkey_vk(cfg.hotkey_toggle) || cfg.hotkey_toggle == cfg.hotkey_menu) {
        cfg.hotkey_toggle = kDefaultHotkeyToggle;
    }
}

void parse_config_string(std::string_view content, FlowConfig& cfg) {
    // Strip UTF-8 BOM if present.
    if (content.size() >= 3 &&
        static_cast<uint8_t>(content[0]) == 0xEF &&
        static_cast<uint8_t>(content[1]) == 0xBB &&
        static_cast<uint8_t>(content[2]) == 0xBF) {
        content.remove_prefix(3);
    }

    size_t pos = 0;
    while (pos < content.size()) {
        size_t eol = content.find('\n', pos);
        if (eol == std::string_view::npos) {
            eol = content.size();
        }
        std::string_view line = content.substr(pos, eol - pos);
        pos = (eol < content.size()) ? (eol + 1) : content.size();

        line = trim_sv(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        const std::string key = to_lower_ascii(trim_sv(line.substr(0, eq)));
        std::string_view val = line.substr(eq + 1);
        const size_t semi = val.find(';');
        if (semi != std::string_view::npos) {
            val = val.substr(0, semi);
        }
        val = trim_sv(val);

        if (key == "enabled") {
            parse_bool_sv(val, cfg.enabled);
        } else if (key == "language") {
            parse_language_value(val, cfg.language);
        } else if (key == "skipstartupcinematics") {
            parse_bool_sv(val, cfg.skip_startup_cinematics);
        } else if (key == "suppresssplashwindow") {
            parse_bool_sv(val, cfg.hide_launcher_splash);
        } else if (key == "preloadarchiveheaders") {
            parse_bool_sv(val, cfg.asset_prewarm);
        } else if (key == "preloadcapmb") {
            uint32_t v = 0;
            if (parse_u32_sv(val, v)) {
                cfg.asset_prewarm_cap_mb = v;
            }
        } else if (key == "workerthreadlimit") {
            parse_task_workers(val, cfg.task_workers);
        } else if (key == "skippostloadsequencewait") {
            parse_bool_sv(val, cfg.skip_phase_waits);
        } else if (key == "fastloadingsequence") {
            parse_bool_sv(val, cfg.fast_loading_sequence);
        } else if (key == "loadingsequencespeed") {
            int v = 0;
            if (parse_int_sv(val, v)) {
                cfg.loading_sequence_speed = v;
            }
        } else if (key == "skippass1terrainwait") {
            parse_bool_sv(val, cfg.skip_pass1_terrain_wait);
        } else if (key == "fastpsohold") {
            parse_bool_sv(val, cfg.fast_pso_hold);
        } else if (key == "booststreamingbudgets") {
            parse_bool_sv(val, cfg.boost_streaming_budgets);
        } else if (key == "loadstreamingmultiplier") {
            int v = 0;
            if (parse_int_sv(val, v)) {
                cfg.streaming_budget_scale = v;
            }
        } else if (key == "unthrottledactorlogin") {
            parse_bool_sv(val, cfg.actor_login_per_frame);
        } else if (key == "fastdialogueforward") {
            parse_bool_sv(val, cfg.fast_dialogue_forward);
        } else if (key == "dialoguefastforwardspeed") {
            int v = 0;
            if (parse_int_sv(val, v)) {
                cfg.dialogue_fast_forward_speed = v;
            }
        } else if (key == "loadingartworkcover") {
            parse_bool_sv(val, cfg.loading_artwork_cover);
        } else if (key == "showloadingcover") {
            parse_bool_sv(val, cfg.show_loading_cover);
        } else if (key == "playreadychime") {
            parse_bool_sv(val, cfg.ready_sound);
        } else if (key == "flashtaskbaronready") {
            parse_bool_sv(val, cfg.flash_when_ready);
        } else if (key == "proberesourceloader") {
            parse_bool_sv(val, cfg.probe_resource_loader);
        } else if (key == "debuglogging") {
            parse_bool_sv(val, cfg.debug_logging);
        } else if (key == "audiofeedback") {
            parse_bool_sv(val, cfg.audio_feedback);
        } else if (key == "overlayopacity") {
            int v = 0;
            if (parse_int_sv(val, v)) {
                cfg.overlay_opacity = static_cast<uint8_t>(std::clamp(v, 0, 255));
            }
        } else if (key == "togglemenu" || key == "hotkeymenu") {
            uint32_t vk = 0;
            if (parse_hotkey_value(val, vk) && vk != 0 && is_safe_hotkey_vk(vk)) {
                cfg.hotkey_menu = vk;
            }
        } else if (key == "toggleenabled" || key == "hotkeytoggle") {
            uint32_t vk = 0;
            if (parse_hotkey_value(val, vk) && is_safe_hotkey_vk(vk)) {
                cfg.hotkey_toggle = vk;
            }
        }
    }

    clamp_config(cfg);
}

std::string serialize_config(const FlowConfig& raw_cfg) {
    FlowConfig cfg = raw_cfg;
    clamp_config(cfg);

    std::ostringstream out;
    out << "; Nax-Flow " << kFlowVersionA << " configuration\r\n"
        << "; Zero-patch startup, transition, and dialogue accelerator for Crimson Desert.\r\n"
        << "; Press " << hotkey_name(cfg.hotkey_menu) << " in-game to open the Dark-Mode settings panel.\r\n"
        << "\r\n"
        << "[General]\r\n"
        << "Enabled=" << (cfg.enabled ? 1 : 0) << "\r\n"
        << "Language=" << language_code(cfg.language) << "\r\n"
        << "AudioFeedback=" << (cfg.audio_feedback ? 1 : 0) << "\r\n"
        << "OverlayOpacity=" << static_cast<unsigned>(cfg.overlay_opacity) << "\r\n"
        << "DebugLogging=" << (cfg.debug_logging ? 1 : 0) << "\r\n"
        << "\r\n"
        << "[Startup]\r\n"
        << "; Replaces unskippable startup logo cinematics with a 1-frame blank MP4 via zero-patch mfplat.dll proxy.\r\n"
        << "; Automatically disarms before save/New-Game loads so in-game cutscenes are never affected.\r\n"
        << "SkipStartupCinematics=" << (cfg.skip_startup_cinematics ? 1 : 0) << "\r\n"
        << "SuppressSplashWindow=" << (cfg.hide_launcher_splash ? 1 : 0) << "\r\n"
        << "PreloadArchiveHeaders=" << (cfg.asset_prewarm ? 1 : 0) << "\r\n"
        << "PreloadCapMB=" << cfg.asset_prewarm_cap_mb << "\r\n"
        << "; Worker pool override at early startup: auto (half logical CPUs on 12+ threads, 6-12), default (engine sizing), or 1-12.\r\n"
        << "WorkerThreadLimit=" << format_task_workers(cfg.task_workers) << "\r\n"
        << "\r\n"
        << "[LoadingBoosts]\r\n"
        << "; Skips post-load sequence animation stalls at stage 21 via writable loading state (preserves stages 4 and 10 for clean terrain transitions).\r\n"
        << "SkipPostLoadSequenceWait=" << (cfg.skip_phase_waits ? 1 : 0) << "\r\n"
        << "; Accelerates loading-screen sequences (sitting/portal/matrix walk) at stages 4, 10, and 22 (1-40x, default 20x).\r\n"
        << "FastLoadingSequence=" << (cfg.fast_loading_sequence ? 1 : 0) << "\r\n"
        << "LoadingSequenceSpeed=" << cfg.loading_sequence_speed << "\r\n"
        << "; Experimental (OFF by default): skips Pass 1 terrain collision wait at stages 13/16 on two-pass initial save loads via cloned heap vtable; Pass 2 always builds real collision.\r\n"
        << "SkipPass1TerrainWait=" << (cfg.skip_pass1_terrain_wait ? 1 : 0) << "\r\n"
        << "; Temporarily lowers the 2.0s Stage 22 PSO progress-bar hold timer to 0.05s during loads and restores exact original.\r\n"
        << "FastPsoHold=" << (cfg.fast_pso_hold ? 1 : 0) << "\r\n"
        << "; Temporarily lifts Static Mesh, Texture, and Actor streaming caps while loading (1-64x, default 16x).\r\n"
        << "BoostStreamingBudgets=" << (cfg.boost_streaming_budgets ? 1 : 0) << "\r\n"
        << "LoadStreamingMultiplier=" << cfg.streaming_budget_scale << "\r\n"
        << "; Allows logging-in actors to complete every frame while a loading screen is active.\r\n"
        << "UnthrottledActorLogin=" << (cfg.actor_login_per_frame ? 1 : 0) << "\r\n"
        << "\r\n"
        << "[Dialogue]\r\n"
        << "; Boosts the native hold Fast-Forward speed during NPC dialogues and cutscenes (2-20x, default 8x).\r\n"
        << "; Applied only during dialogues/cutscenes or while holding Fast-Forward and auto-restored outside dialogues.\r\n"
        << "FastDialogueForward=" << (cfg.fast_dialogue_forward ? 1 : 0) << "\r\n"
        << "DialogueFastForwardSpeed=" << cfg.dialogue_fast_forward_speed << "\r\n"
        << "\r\n"
        << "[LoadingUI]\r\n"
        << "LoadingArtworkCover=" << (cfg.loading_artwork_cover ? 1 : 0) << "\r\n"
        << "ShowLoadingCover=" << (cfg.show_loading_cover ? 1 : 0) << "\r\n"
        << "PlayReadyChime=" << (cfg.ready_sound ? 1 : 0) << "\r\n"
        << "FlashTaskbarOnReady=" << (cfg.flash_when_ready ? 1 : 0) << "\r\n"
        << "\r\n"
        << "[Diagnostics]\r\n"
        << "; One-shot read-only probe of ResourceLoader for future zero-patch loose-file overrides.\r\n"
        << "ProbeResourceLoader=" << (cfg.probe_resource_loader ? 1 : 0) << "\r\n"
        << "\r\n"
        << "[Hotkeys]\r\n"
        << "; Disjoint from Nax-AutoLoot (Insert, F7..F11), Nax-QuestHelper (F5, F6), and Nax-HDRFix (F3, F4).\r\n"
        << "ToggleMenu=" << hotkey_name(cfg.hotkey_menu) << "\r\n"
        << "ToggleEnabled=" << hotkey_name(cfg.hotkey_toggle) << "\r\n";
    return out.str();
}

bool save_config_file_atomic(const std::wstring& path, const FlowConfig& cfg) {
    static std::mutex s_save_mu;
    static std::atomic<uint64_t> s_tmp_seq{0};
    std::lock_guard<std::mutex> lk(s_save_mu);

    const std::string data = serialize_config(cfg);
    const uint64_t seq = s_tmp_seq.fetch_add(1, std::memory_order_relaxed) + 1;
    const std::wstring tmp_path = path + L".tmp." + std::to_wstring(GetCurrentThreadId()) + L"." + std::to_wstring(seq);

    HANDLE h = CreateFileW(
        tmp_path.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD written = 0;
    const BOOL ok = WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    const BOOL flushed = ok ? FlushFileBuffers(h) : FALSE;
    CloseHandle(h);
    if (!ok || !flushed || written != static_cast<DWORD>(data.size())) {
        DeleteFileW(tmp_path.c_str());
        return false;
    }

    if (!MoveFileExW(tmp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp_path.c_str());
        return false;
    }
    return true;
}

ConfigLoadStatus load_or_create_config_file(const std::wstring& path, FlowConfig& out_cfg) {
    out_cfg = default_config();
    std::string content;
    if (read_file_to_string(path, content)) {
        parse_config_string(content, out_cfg);
        return ConfigLoadStatus::Loaded;
    }

    const DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES) {
        return ConfigLoadStatus::IoError;
    }
    if (save_config_file_atomic(path, out_cfg)) {
        return ConfigLoadStatus::Created;
    }
    return ConfigLoadStatus::IoError;
}

bool reload_config_file(const std::wstring& path, FlowConfig& out_cfg) {
    std::string content;
    if (!read_file_to_string(path, content)) {
        return false;
    }
    FlowConfig parsed = default_config();
    parse_config_string(content, parsed);
    out_cfg = parsed;
    return true;
}

} // namespace nax::flow
