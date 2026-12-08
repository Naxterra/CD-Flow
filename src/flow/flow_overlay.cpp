#include "flow_overlay.h"

#include "../common/hotkey_chord.h"
#include "../common/logger.h"
#include "../common/ui_sound.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace nax::flow {

namespace {

constexpr wchar_t kMenuClassName[] = L"NaxFlowOverlayWindow";
constexpr wchar_t kToastClassName[] = L"NaxFlowToastWindow";
constexpr wchar_t kCoverClassName[] = L"NaxFlowCoverWindow";

constexpr UINT kMsgToggleVis = WM_APP + 0x11;
constexpr UINT kMsgRefreshUi = WM_APP + 0x12;
constexpr UINT kMsgShowToast = WM_APP + 0x13;
constexpr UINT kMsgSyncCover = WM_APP + 0x14;
constexpr UINT kMsgShutdown = WM_APP + 0x15;

constexpr UINT_PTR kTimerToastHide = 1;
constexpr UINT_PTR kTimerCoverPulse = 2;

constexpr int kPanelWidth = 560;
constexpr int kPanelHeight = 680;
constexpr int kMinPanelWidth = 540;
constexpr int kMinPanelHeight = 360;
constexpr int kMaxPanelWidth = 960;
constexpr int kMaxPanelHeight = 1400;
constexpr int kResizeBorder = 6;
constexpr int kResizeCorner = 14;
constexpr int kHeaderHeight = 52;
constexpr int kCardStatusH = 132;
constexpr int kCardDialogueH = 110;
constexpr int kCardStartupH = 186;
constexpr int kCardBoostsH = 300;
constexpr int kCardUiH = 262;
constexpr int kTotalContentHeight =
    12 + kCardStatusH + 12 + kCardDialogueH + 12 + kCardStartupH + 12 + kCardBoostsH + 12 + kCardUiH + 16;
constexpr int kToastWidth = 340;
constexpr int kToastHeight = 42;
constexpr int kCoverWidth = 420;
constexpr int kCoverHeight = 94;

// Dark-mode palette matching Nax-HDRFix and Nax-AutoLoot.
constexpr COLORREF kColBg = RGB(19, 21, 26);
constexpr COLORREF kColCard = RGB(28, 32, 41);
constexpr COLORREF kColCardBorder = RGB(45, 52, 66);
constexpr COLORREF kColHeader = RGB(23, 26, 34);
constexpr COLORREF kColPillIdle = RGB(37, 42, 54);
constexpr COLORREF kColPillActive = RGB(229, 169, 59);
constexpr COLORREF kColEmerald = RGB(52, 211, 153);
constexpr COLORREF kColEmeraldBg = RGB(22, 56, 46);
constexpr COLORREF kColMutedBg = RGB(44, 48, 58);
constexpr COLORREF kColText = RGB(232, 236, 244);
constexpr COLORREF kColMuted = RGB(144, 154, 173);
constexpr COLORREF kColDarkText = RGB(18, 20, 24);

struct Tr {
    const wchar_t* en;
    const wchar_t* de;
};

const wchar_t* tr(UiLanguage lang, const Tr& t) noexcept {
    return (lang == UiLanguage::German) ? t.de : t.en;
}

void fill_round_rect(HDC dc, const RECT& rc, int radius, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_br = SelectObject(dc, br);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_br);
    DeleteObject(pen);
    DeleteObject(br);
}

void draw_text_line(HDC dc, HFONT font, const RECT& rc, const wchar_t* text, COLORREF color, UINT fmt) {
    HGDIOBJ old_f = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT copy = rc;
    DrawTextW(dc, text, -1, &copy, fmt | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, old_f);
}

bool point_in_rect(const RECT& rc, int x, int y) noexcept {
    return x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom;
}

std::wstring widen_ascii(const char* s) {
    std::wstring out;
    if (!s) {
        return out;
    }
    while (*s) {
        out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*s++)));
    }
    return out;
}

} // namespace

bool FlowOverlay::start(HMODULE module_handle, const FlowConfig& initial_cfg, std::wstring ini_path, PazArtArchive* art_archive) {
    if (running_.exchange(true, std::memory_order_acq_rel)) {
        return true;
    }
    module_ = module_handle;
    art_archive_ = art_archive;
    ini_path_ = std::move(ini_path);
    {
        std::lock_guard<std::mutex> lk(mu_);
        cfg_ = initial_cfg;
        clamp_config(cfg_);
    }
    thread_ = CreateThread(nullptr, 0, &FlowOverlay::ui_thread_proc, this, 0, nullptr);
    if (!thread_) {
        running_.store(false, std::memory_order_release);
        return false;
    }
    return true;
}

void FlowOverlay::stop() {
    if (!running_.exchange(false, std::memory_order_seq_cst)) {
        return;
    }
    HWND hw = hwnd_.load(std::memory_order_seq_cst);
    if (hw && IsWindow(hw)) {
        PostMessageW(hw, kMsgShutdown, 0, 0);
    }
    const DWORD tid = thread_id_.load(std::memory_order_seq_cst);
    if (tid != 0) {
        PostThreadMessageW(tid, WM_QUIT, 0, 0);
    }
    if (thread_) {
        WaitForSingleObject(thread_, 2000);
        CloseHandle(thread_);
        thread_ = nullptr;
    }
    thread_id_.store(0, std::memory_order_seq_cst);
    hwnd_.store(nullptr, std::memory_order_seq_cst);
    toast_hwnd_.store(nullptr, std::memory_order_seq_cst);
    cover_hwnd_.store(nullptr, std::memory_order_seq_cst);
}

void FlowOverlay::toggle_visibility() {
    HWND hw = hwnd_.load(std::memory_order_acquire);
    if (hw && IsWindow(hw)) {
        PostMessageW(hw, kMsgToggleVis, 0, 0);
    }
}

bool FlowOverlay::is_visible() const noexcept {
    return visible_.load(std::memory_order_acquire);
}

void FlowOverlay::show_status_toast(const std::wstring& text, bool active_accent) {
    {
        std::lock_guard<std::mutex> lk(mu_);
        toast_text_ = text;
        toast_active_accent_ = active_accent;
    }
    HWND thw = toast_hwnd_.load(std::memory_order_acquire);
    if (thw && IsWindow(thw)) {
        PostMessageW(thw, kMsgShowToast, 0, 0);
    }
}

bool FlowOverlay::has_pending_config_activity() const noexcept {
    if (capturing_hotkey_.load(std::memory_order_acquire)) {
        return true;
    }
    const uint64_t now = GetTickCount64();
    const uint64_t end_ms = last_capture_end_ms_.load(std::memory_order_acquire);
    if (end_ms != 0 && now >= end_ms && (now - end_ms) < 400u) {
        return true;
    }
    std::lock_guard<std::mutex> lk(mu_);
    return cfg_dirty_for_worker_ || pending_save_;
}

bool FlowOverlay::consume_config_update(FlowConfig& out_cfg) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!cfg_dirty_for_worker_) {
        return false;
    }
    out_cfg = cfg_;
    cfg_dirty_for_worker_ = false;
    return true;
}

void FlowOverlay::try_sync_external_config(const FlowConfig& cfg) {
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (cfg_dirty_for_worker_ || pending_save_) {
            return;
        }
        cfg_ = cfg;
        clamp_config(cfg_);
    }
    HWND hw = hwnd_.load(std::memory_order_acquire);
    if (hw && IsWindow(hw)) {
        PostMessageW(hw, kMsgRefreshUi, 0, 0);
    }
}

void FlowOverlay::update_diagnostics(const FlowDiagnostics& diag, HWND game_hwnd) {
    bool cover_changed = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        cover_changed = (diag_.in_loading != diag.in_loading) ||
                        (diag_.loading_state != diag.loading_state) ||
                        (game_hwnd_ != game_hwnd);
        diag_ = diag;
        game_hwnd_ = game_hwnd;
    }
    HWND hw = hwnd_.load(std::memory_order_acquire);
    if (hw && IsWindow(hw) && visible_.load(std::memory_order_acquire)) {
        PostMessageW(hw, kMsgRefreshUi, 0, 0);
    }
    HWND chw = cover_hwnd_.load(std::memory_order_acquire);
    if (chw && IsWindow(chw) && (cover_changed || diag.in_loading)) {
        PostMessageW(chw, kMsgSyncCover, 0, 0);
    }
}

DWORD WINAPI FlowOverlay::ui_thread_proc(LPVOID param) {
    auto* self = reinterpret_cast<FlowOverlay*>(param);
    if (!self) {
        return 0;
    }
    // Force message queue creation before exposing thread_id_ so PostThreadMessageW never races.
    MSG peek_init{};
    PeekMessageW(&peek_init, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    self->thread_id_.store(GetCurrentThreadId(), std::memory_order_seq_cst);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &FlowOverlay::wnd_proc;
    wc.hInstance = self->module_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kMenuClassName;
    RegisterClassExW(&wc);

    WNDCLASSEXW twc{};
    twc.cbSize = sizeof(twc);
    twc.style = CS_HREDRAW | CS_VREDRAW;
    twc.lpfnWndProc = &FlowOverlay::toast_wnd_proc;
    twc.hInstance = self->module_;
    twc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    twc.lpszClassName = kToastClassName;
    RegisterClassExW(&twc);

    WNDCLASSEXW cwc{};
    cwc.cbSize = sizeof(cwc);
    cwc.style = CS_HREDRAW | CS_VREDRAW;
    cwc.lpfnWndProc = &FlowOverlay::cover_wnd_proc;
    cwc.hInstance = self->module_;
    cwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cwc.lpszClassName = kCoverClassName;
    RegisterClassExW(&cwc);

    HWND hw = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
        kMenuClassName,
        L"Nax-Flow",
        WS_POPUP,
        100, 100, kPanelWidth, kPanelHeight,
        nullptr, nullptr, self->module_, self);

    HWND thw = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
        kToastClassName,
        L"Nax-Flow Toast",
        WS_POPUP,
        100, 40, kToastWidth, kToastHeight,
        nullptr, nullptr, self->module_, self);

    HWND chw = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
        kCoverClassName,
        L"Nax-Flow Cover",
        WS_POPUP,
        100, 100, kCoverWidth, kCoverHeight,
        nullptr, nullptr, self->module_, self);

    if (!hw) {
        self->release_cover_backbuffer();
    self->release_cover_art_bitmap();
    if (chw && IsWindow(chw)) DestroyWindow(chw);
        if (thw && IsWindow(thw)) DestroyWindow(thw);
        UnregisterClassW(kCoverClassName, self->module_);
        UnregisterClassW(kToastClassName, self->module_);
        UnregisterClassW(kMenuClassName, self->module_);
        return 0;
    }

    uint8_t alpha = 242;
    {
        std::lock_guard<std::mutex> lk(self->mu_);
        alpha = self->cfg_.overlay_opacity;
    }
    SetLayeredWindowAttributes(hw, 0, alpha, LWA_ALPHA);
    self->hwnd_.store(hw, std::memory_order_seq_cst);
    if (thw) {
        SetLayeredWindowAttributes(thw, 0, 238, LWA_ALPHA);
        self->toast_hwnd_.store(thw, std::memory_order_seq_cst);
    }
    if (chw) {
        SetLayeredWindowAttributes(chw, 0, 236, LWA_ALPHA);
        self->cover_hwnd_.store(chw, std::memory_order_seq_cst);
    }

    MSG msg{};
    while (self->running_.load(std::memory_order_seq_cst) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    self->release_cover_backbuffer();
    self->release_cover_art_bitmap();
    if (chw && IsWindow(chw)) DestroyWindow(chw);
    if (thw && IsWindow(thw)) DestroyWindow(thw);
    if (hw && IsWindow(hw)) DestroyWindow(hw);
    UnregisterClassW(kCoverClassName, self->module_);
    UnregisterClassW(kToastClassName, self->module_);
    UnregisterClassW(kMenuClassName, self->module_);
    return 0;
}

LRESULT CALLBACK FlowOverlay::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FlowOverlay* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<FlowOverlay*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<FlowOverlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->handle_message(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK FlowOverlay::toast_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FlowOverlay* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<FlowOverlay*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<FlowOverlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->handle_toast_message(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK FlowOverlay::cover_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FlowOverlay* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<FlowOverlay*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<FlowOverlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->handle_cover_message(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

void FlowOverlay::position_window(HWND hwnd) {
    if (has_positioned_) {
        RECT wr{};
        if (GetWindowRect(hwnd, &wr)) {
            panel_width_ = std::clamp<int>(wr.right - wr.left, kMinPanelWidth, kMaxPanelWidth);
            panel_height_ = std::clamp<int>(wr.bottom - wr.top, kMinPanelHeight, kMaxPanelHeight);
            HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            int x = wr.left;
            int y = wr.top;
            if (GetMonitorInfoW(mon, &mi)) {
                const int max_x = std::max<int>(mi.rcWork.left, mi.rcWork.right - panel_width_);
                const int max_y = std::max<int>(mi.rcWork.top, mi.rcWork.bottom - panel_height_);
                x = std::clamp<int>(x, mi.rcWork.left, max_x);
                y = std::clamp<int>(y, mi.rcWork.top, max_y);
            }
            SetWindowPos(hwnd, HWND_TOPMOST, x, y, panel_width_, panel_height_, SWP_NOACTIVATE);
            return;
        }
    }

    HWND game = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        game = game_hwnd_;
    }
    RECT area{};
    if (game && IsWindow(game) && GetWindowRect(game, &area)) {
        const int x = area.left + std::max<int>(24, static_cast<int>((area.right - area.left) - panel_width_) / 2);
        const int y = area.top + std::max<int>(24, static_cast<int>((area.bottom - area.top) - panel_height_) / 2);
        SetWindowPos(hwnd, HWND_TOPMOST, x, y, panel_width_, panel_height_, SWP_NOACTIVATE);
        has_positioned_ = true;
    } else {
        HMONITOR mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi)) {
            const int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - panel_width_) / 2;
            const int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - panel_height_) / 2;
            SetWindowPos(hwnd, HWND_TOPMOST, x, y, panel_width_, panel_height_, SWP_NOACTIVATE);
            has_positioned_ = true;
        }
    }
}

void FlowOverlay::position_toast_window(HWND hwnd) {
    HWND game = nullptr;
    {
        std::lock_guard<std::mutex> lk(mu_);
        game = game_hwnd_;
    }
    RECT area{};
    if (game && IsWindow(game) && GetWindowRect(game, &area)) {
        const int x = area.left + ((area.right - area.left) - kToastWidth) / 2;
        const int y = area.top + 36;
        SetWindowPos(hwnd, HWND_TOPMOST, x, y, kToastWidth, kToastHeight, SWP_NOACTIVATE);
    } else {
        SetWindowPos(hwnd, HWND_TOPMOST, 40, 40, kToastWidth, kToastHeight, SWP_NOACTIVATE);
    }
}

void FlowOverlay::release_cover_art_bitmap() noexcept {
    if (cover_art_bmp_) {
        DeleteObject(cover_art_bmp_);
        cover_art_bmp_ = nullptr;
    }
    cover_art_key_.clear();
    cover_art_w_ = 0;
    cover_art_h_ = 0;
}

void FlowOverlay::release_cover_backbuffer() noexcept {
    if (cover_back_bmp_) {
        DeleteObject(cover_back_bmp_);
        cover_back_bmp_ = nullptr;
    }
    cover_back_w_ = 0;
    cover_back_h_ = 0;
    cover_scene_dirty_ = true;
    cover_has_progress_rc_ = false;
}

void FlowOverlay::ensure_cover_art_loaded(const std::string& art_key) {
    if (art_key == cover_art_key_) {
        return;
    }
    release_cover_art_bitmap();
    cover_art_key_ = art_key;
    if (art_key.empty() || !art_archive_) {
        return;
    }
    DecodedArtImage decoded{};
    if (!art_archive_->load_art_cached(art_key, decoded) || !decoded.valid()) {
        return;
    }
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = static_cast<LONG>(decoded.width);
    bmi.bmiHeader.biHeight = -static_cast<LONG>(decoded.height); // Top-down DIB.
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib || !bits) {
        if (dib) DeleteObject(dib);
        return;
    }
    std::memcpy(bits, decoded.bgra.data(), decoded.bgra.size());
    cover_art_bmp_ = dib;
    cover_art_w_ = decoded.width;
    cover_art_h_ = decoded.height;
}

void FlowOverlay::update_cover_window() {
    HWND chw = cover_hwnd_.load(std::memory_order_acquire);
    if (!chw || !IsWindow(chw)) {
        return;
    }
    bool full_art = false;
    bool compact_banner = false;
    HWND game = nullptr;
    uint8_t cur_stage = 0;
    uint64_t cur_qsec = 0;
    std::string cur_art_key;
    std::wstring cur_title;
    {
        std::lock_guard<std::mutex> lk(mu_);
        // Show the fullscreen artwork cover on save/fast-travel loads (skip initial pre-menu boot load total_loads == 0).
        full_art = cfg_.enabled && cfg_.loading_artwork_cover && diag_.in_loading && diag_.total_loads >= 1u;
        compact_banner = !full_art && cfg_.enabled && cfg_.show_loading_cover && diag_.in_loading;
        game = game_hwnd_;
        cur_stage = diag_.loading_state;
        cur_qsec = diag_.active_load_ms / 250u;
        cur_art_key = diag_.loading_art_key;
        cur_title = diag_.loading_area_title;
    }

    if (full_art) {
        // Hide immediately if the game is minimized or the user Alt-Tabbed to another application.
        DWORD fg_pid = 0;
        if (HWND fg = GetForegroundWindow()) {
            GetWindowThreadProcessId(fg, &fg_pid);
        }
        if (!game || !IsWindow(game) || IsIconic(game) || fg_pid != GetCurrentProcessId()) {
            full_art = false;
        }
    }

    const bool show = full_art || compact_banner;
    if (!show) {
        if (IsWindowVisible(chw)) {
            KillTimer(chw, kTimerCoverPulse);
            ShowWindow(chw, SW_HIDE);
        }
        release_cover_backbuffer();
        last_cover_pos_valid_ = false;
        last_cover_stage_ = 0xFF;
        last_cover_quarter_sec_ = 0xFFFFFFFFFFFFFFFFull;
        return;
    }

    HWND z_after = HWND_TOPMOST;
    HWND main_hw = hwnd_.load(std::memory_order_acquire);
    if (visible_.load(std::memory_order_acquire) && main_hw && IsWindow(main_hw) && IsWindowVisible(main_hw)) {
        z_after = main_hw;
    }

    int target_x = 0;
    int target_y = 0;
    int target_w = kCoverWidth;
    int target_h = kCoverHeight;
    bool have_rect = false;

    if (full_art) {
        if (!cover_fullscreen_mode_) {
            SetLayeredWindowAttributes(chw, 0, 255, LWA_ALPHA);
            cover_fullscreen_mode_ = true;
            cover_scene_dirty_ = true;
            last_cover_pos_valid_ = false;
        }
        RECT cr{};
        POINT tl{0, 0};
        if (GetClientRect(game, &cr) && (cr.right - cr.left) >= 320 && (cr.bottom - cr.top) >= 240 &&
            ClientToScreen(game, &tl)) {
            target_x = tl.x;
            target_y = tl.y;
            target_w = cr.right - cr.left;
            target_h = cr.bottom - cr.top;
            have_rect = true;
        } else {
            RECT wr{};
            if (GetWindowRect(game, &wr)) {
                target_x = wr.left;
                target_y = wr.top;
                target_w = wr.right - wr.left;
                target_h = wr.bottom - wr.top;
                have_rect = true;
            }
        }
    } else {
        if (cover_fullscreen_mode_) {
            SetLayeredWindowAttributes(chw, 0, 236, LWA_ALPHA);
            cover_fullscreen_mode_ = false;
            release_cover_backbuffer();
            last_cover_pos_valid_ = false;
        }
        RECT area{};
        if (game && IsWindow(game) && GetWindowRect(game, &area)) {
            target_x = area.left + ((area.right - area.left) - kCoverWidth) / 2;
            target_y = area.bottom - kCoverHeight - 54;
            target_w = kCoverWidth;
            target_h = kCoverHeight;
            have_rect = true;
        }
    }

    bool geom_changed = false;
    if (have_rect &&
        (!last_cover_pos_valid_ ||
         target_x != last_cover_x_ || target_y != last_cover_y_ ||
         target_w != last_cover_w_ || target_h != last_cover_h_ ||
         z_after != last_cover_z_)) {
        SetWindowPos(chw, z_after, target_x, target_y, target_w, target_h, SWP_NOACTIVATE);
        last_cover_x_ = target_x;
        last_cover_y_ = target_y;
        last_cover_w_ = target_w;
        last_cover_h_ = target_h;
        last_cover_z_ = z_after;
        last_cover_pos_valid_ = true;
        geom_changed = true;
    }

    const bool just_shown = !IsWindowVisible(chw);
    if (just_shown) {
        ShowWindow(chw, SW_SHOWNOACTIVATE);
        SetTimer(chw, kTimerCoverPulse, 250, nullptr);
    }

    const bool scene_changed = geom_changed || just_shown ||
        (cur_art_key != cover_rendered_art_key_) || (cur_title != cover_rendered_title_);
    const bool progress_changed = (cur_stage != last_cover_stage_) || (cur_qsec != last_cover_quarter_sec_);
    if (scene_changed) {
        cover_scene_dirty_ = true;
        last_cover_stage_ = cur_stage;
        last_cover_quarter_sec_ = cur_qsec;
        InvalidateRect(chw, nullptr, FALSE);
    } else if (progress_changed) {
        last_cover_stage_ = cur_stage;
        last_cover_quarter_sec_ = cur_qsec;
        if (full_art && cover_has_progress_rc_) {
            InvalidateRect(chw, &cover_progress_rc_, FALSE);
        } else {
            InvalidateRect(chw, nullptr, FALSE);
        }
    }
}

void FlowOverlay::clamp_scroll(HWND hwnd) noexcept {
    scroll_y_ = std::clamp(scroll_y_, 0, std::max(0, max_scroll_y_));
    if (hwnd && IsWindow(hwnd)) {
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void FlowOverlay::finish_commit_unlocked(const FlowConfig& copy, bool save_now, bool play_sound, bool audio) {
    if (save_now) {
        save_config_file_atomic(ini_path_, copy);
        std::lock_guard<std::mutex> lk(mu_);
        pending_save_ = false;
    }
    if (play_sound && audio) {
        play_ui_sound_async(UiSoundKind::ToggleOn);
    }
    HWND hw = hwnd_.load(std::memory_order_acquire);
    if (hw && IsWindow(hw)) {
        SetLayeredWindowAttributes(hw, 0, copy.overlay_opacity, LWA_ALPHA);
        InvalidateRect(hw, nullptr, FALSE);
    }
    update_cover_window();
}

void FlowOverlay::commit_edit(bool save_now, bool play_sound) {
    FlowConfig copy{};
    bool audio = true;
    {
        std::lock_guard<std::mutex> lk(mu_);
        clamp_config(cfg_);
        cfg_dirty_for_worker_ = true;
        pending_save_ = true;
        copy = cfg_;
        audio = cfg_.audio_feedback;
    }
    finish_commit_unlocked(copy, save_now, play_sound, audio);
}

LRESULT FlowOverlay::handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case kMsgShutdown:
            PostQuitMessage(0);
            return 0;
        case WM_CLOSE:
            if (!running_.load(std::memory_order_seq_cst)) {
                PostQuitMessage(0);
            } else {
                // Alt+F4 on the overlay hides the menu instead of killing the UI thread permanently.
                visible_.store(false, std::memory_order_release);
                capture_hotkey_slot_ = -1;
                capturing_hotkey_.store(false, std::memory_order_release);
                ShowWindow(hwnd, SW_HIDE);
            }
            return 0;
        case kMsgToggleVis: {
            const bool next = !visible_.load(std::memory_order_acquire);
            visible_.store(next, std::memory_order_release);
            if (next) {
                capture_hotkey_slot_ = -1;
                capturing_hotkey_.store(false, std::memory_order_release);
                position_window(hwnd);
                ShowWindow(hwnd, SW_SHOW);
                SetForegroundWindow(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                capture_hotkey_slot_ = -1;
                capturing_hotkey_.store(false, std::memory_order_release);
                ShowWindow(hwnd, SW_HIDE);
            }
            return 0;
        }
        case kMsgRefreshUi: {
            uint8_t alpha = 242;
            {
                std::lock_guard<std::mutex> lk(mu_);
                alpha = cfg_.overlay_opacity;
            }
            SetLayeredWindowAttributes(hwnd, 0, alpha, LWA_ALPHA);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            if (mmi) {
                mmi->ptMinTrackSize.x = kMinPanelWidth;
                mmi->ptMinTrackSize.y = kMinPanelHeight;
                mmi->ptMaxTrackSize.x = kMaxPanelWidth;
                mmi->ptMaxTrackSize.y = kMaxPanelHeight;
            }
            return 0;
        }
        case WM_NCHITTEST: {
            POINT pt{static_cast<int>(static_cast<int16_t>(LOWORD(lp))), static_cast<int>(static_cast<int16_t>(HIWORD(lp)))};
            RECT wr{};
            GetWindowRect(hwnd, &wr);
            const int lx = pt.x - wr.left;
            const int ly = pt.y - wr.top;
            const int rw = wr.right - wr.left;
            const int rh = wr.bottom - wr.top;

            if (lx >= rw - kResizeCorner && ly >= rh - kResizeCorner) return HTBOTTOMRIGHT;
            if (lx < kResizeCorner && ly >= rh - kResizeCorner) return HTBOTTOMLEFT;
            if (lx >= rw - kResizeCorner && ly < kResizeBorder) return HTTOPRIGHT;
            if (lx < kResizeCorner && ly < kResizeBorder) return HTTOPLEFT;
            if (lx < kResizeBorder) return HTLEFT;
            if (lx >= rw - kResizeBorder) return HTRIGHT;
            if (ly < kResizeBorder) return HTTOP;
            if (ly >= rh - kResizeBorder) return HTBOTTOM;
            return HTCLIENT;
        }
        case WM_SIZE: {
            const int nw = static_cast<int>(LOWORD(lp));
            const int nh = static_cast<int>(HIWORD(lp));
            if (nw > 0 && nh > 0) {
                panel_width_ = nw;
                panel_height_ = nh;
                const int viewport_h = std::max(1, nh - kHeaderHeight);
                max_scroll_y_ = std::max(0, kTotalContentHeight - viewport_h);
                scroll_y_ = std::clamp(scroll_y_, 0, max_scroll_y_);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_PAINT:
            on_paint(hwnd);
            return 0;
        case WM_LBUTTONDOWN:
            on_mouse_down(hwnd, static_cast<int>(static_cast<int16_t>(LOWORD(lp))), static_cast<int>(static_cast<int16_t>(HIWORD(lp))));
            return 0;
        case WM_MOUSEMOVE:
            on_mouse_move(hwnd, static_cast<int>(static_cast<int16_t>(LOWORD(lp))), static_cast<int>(static_cast<int16_t>(HIWORD(lp))));
            return 0;
        case WM_LBUTTONUP:
            on_mouse_up(hwnd);
            return 0;
        case WM_CAPTURECHANGED:
            dragging_window_ = false;
            dragging_scrollbar_ = false;
            return 0;
        case WM_MOUSEWHEEL:
            on_mouse_wheel(hwnd, GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        case WM_KEYDOWN:
            if (capture_hotkey_slot_ >= 0 && (lp & 0x40000000) != 0) {
                return 0;
            }
            on_key_down(hwnd, wp);
            return 0;
        case WM_SYSKEYDOWN:
            if (capture_hotkey_slot_ >= 0) {
                if ((lp & 0x40000000) == 0) {
                    on_key_down(hwnd, wp);
                }
                return 0;
            }
            break;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (capture_hotkey_slot_ >= 0 && nax::hk::is_modifier_vk(static_cast<uint32_t>(wp))) {
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            break;
        case WM_MBUTTONDOWN:
            if (capture_hotkey_slot_ >= 0) {
                on_key_down(hwnd, VK_MBUTTON);
                return 0;
            }
            break;
        case WM_XBUTTONDOWN:
            if (capture_hotkey_slot_ >= 0) {
                const WORD xb = HIWORD(wp);
                on_key_down(hwnd, (xb == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2);
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT FlowOverlay::handle_toast_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case kMsgShowToast:
            position_toast_window(hwnd);
            ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            InvalidateRect(hwnd, nullptr, FALSE);
            SetTimer(hwnd, kTimerToastHide, 2400, nullptr);
            return 0;
        case WM_TIMER:
            if (wp == kTimerToastHide) {
                KillTimer(hwnd, kTimerToastHide);
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            on_toast_paint(hwnd);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT FlowOverlay::handle_cover_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case kMsgSyncCover:
            update_cover_window();
            return 0;
        case WM_TIMER:
            if (wp == kTimerCoverPulse) {
                update_cover_window();
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            on_cover_paint(hwnd);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void FlowOverlay::on_toast_paint(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc{};
    GetClientRect(hwnd, &rc);

    std::wstring text;
    bool accent = true;
    {
        std::lock_guard<std::mutex> lk(mu_);
        text = toast_text_;
        accent = toast_active_accent_;
    }

    HFONT font = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    fill_round_rect(dc, rc, 10, kColCard, accent ? kColEmerald : kColPillActive);
    RECT txt_rc{rc.left + 14, rc.top, rc.right - 14, rc.bottom};
    draw_text_line(dc, font, txt_rc, text.c_str(), kColText, DT_CENTER | DT_VCENTER);
    DeleteObject(font);
    EndPaint(hwnd, &ps);
}

void FlowOverlay::on_cover_paint(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int vw = rc.right - rc.left;
    const int vh = rc.bottom - rc.top;
    if (vw <= 0 || vh <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }

    FlowConfig cfg{};
    FlowDiagnostics diag{};
    {
        std::lock_guard<std::mutex> lk(mu_);
        cfg = cfg_;
        diag = diag_;
    }

    const uint32_t term = std::max<uint32_t>(1u, diag.terminal_state);
    const uint32_t cur = std::min<uint32_t>(diag.loading_state, term);
    const float pct = (term > 1u) ? (static_cast<float>(cur) / static_cast<float>(term)) : 0.0f;

    if (cover_fullscreen_mode_) {
        ensure_cover_art_loaded(diag.loading_art_key);

        // Reuse a persistent offscreen backbuffer so timer ticks never reallocate a 20 MB bitmap on ultrawide.
        if (!cover_back_bmp_ || cover_back_w_ != vw || cover_back_h_ != vh) {
            release_cover_backbuffer();
            cover_back_bmp_ = CreateCompatibleBitmap(dc, vw, vh);
            cover_back_w_ = vw;
            cover_back_h_ = vh;
            cover_scene_dirty_ = true;
        }
        if (!cover_back_bmp_) {
            EndPaint(hwnd, &ps);
            return;
        }

        if (diag.loading_art_key != cover_rendered_art_key_ ||
            diag.loading_area_title != cover_rendered_title_ ||
            diag.loading_area_desc != cover_rendered_desc_ ||
            cfg.language != cover_rendered_lang_) {
            cover_scene_dirty_ = true;
        }

        HDC mem_dc = CreateCompatibleDC(dc);
        HGDIOBJ old_back = SelectObject(mem_dc, cover_back_bmp_);

        // Deep obsidian full-window backdrop (completely masks 20x Stage 22 fast-forward visuals).
        constexpr COLORREF kObsidianBg = RGB(10, 11, 15);
        constexpr COLORREF kCodexCardBg = RGB(18, 20, 26);
        constexpr COLORREF kCodexBronze = RGB(168, 134, 82);
        constexpr COLORREF kCodexBronzeBorder = RGB(96, 78, 52);
        constexpr COLORREF kCodexLoreText = RGB(188, 194, 206);

        HFONT f_meta = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        wchar_t stage_line[160]{};
        std::swprintf(stage_line, 160, L"NAX-FLOW  |  %s %u/%u  (%.1fs)  |  %s %dx",
            tr(cfg.language, {L"Stage", L"Phase"}),
            cur, term,
            static_cast<double>(diag.active_load_ms) / 1000.0,
            tr(cfg.language, {L"Streaming", L"Streaming"}),
            (diag.boosts_active && cfg.boost_streaming_budgets) ? cfg.streaming_budget_scale : 1);

        const bool has_art = (cover_art_bmp_ != nullptr && cover_art_w_ > 0 && cover_art_h_ > 0);
        const bool is_square_codex = has_art && (cover_art_w_ == cover_art_h_);

        auto paint_progress_strip = [&](const RECT& strip, COLORREF strip_bg, DWORD align, int bar_inset) {
            HBRUSH sbr = CreateSolidBrush(strip_bg);
            FillRect(mem_dc, &strip, sbr);
            DeleteObject(sbr);
            draw_text_line(mem_dc, f_meta, RECT{strip.left, strip.top, strip.right, strip.top + 22},
                stage_line, kColMuted, align | DT_VCENTER);
            RECT track{strip.left + bar_inset, strip.top + 30, strip.right - bar_inset, strip.top + 40};
            fill_round_rect(mem_dc, track, 5, kColPillIdle, kColCardBorder);
            const int fill_w = std::max<int>(10, static_cast<int>(static_cast<float>(track.right - track.left) * pct));
            RECT bar{track.left, track.top, std::min<LONG>(track.right, track.left + fill_w), track.bottom};
            fill_round_rect(mem_dc, bar, 5, kCodexBronze, kCodexBronze);
        };

        if (cover_scene_dirty_) {
            HBRUSH bg_br = CreateSolidBrush(kObsidianBg);
            FillRect(mem_dc, &rc, bg_br);
            DeleteObject(bg_br);

            HFONT f_kicker = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            HFONT f_heading = CreateFontW(-28, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            HFONT f_lore = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

            if (is_square_codex) {
                const int art_sz = std::min<int>({static_cast<int>(cover_art_w_), 512, std::max<int>(240, vh - 180), std::max<int>(240, (vw - 160) / 2)});
                const int pad = 28;
                const int text_col_w = std::clamp<int>(vw - art_sz - 220, 320, 480);
                const int card_w = pad + art_sz + 32 + text_col_w + pad;
                const int card_h = pad + art_sz + pad;
                const int cx = (vw - card_w) / 2;
                const int cy = (vh - card_h) / 2;

                RECT card{cx, cy, cx + card_w, cy + card_h};
                fill_round_rect(mem_dc, card, 14, kCodexCardBg, kCodexBronzeBorder);

                const int ax = cx + pad;
                const int ay = cy + pad;
                RECT art_frame{ax - 2, ay - 2, ax + art_sz + 2, ay + art_sz + 2};
                fill_round_rect(mem_dc, art_frame, 4, kObsidianBg, kCodexBronze);

                HDC src_dc = CreateCompatibleDC(mem_dc);
                HGDIOBJ old_src = SelectObject(src_dc, cover_art_bmp_);
                if (art_sz == static_cast<int>(cover_art_w_)) {
                    BitBlt(mem_dc, ax, ay, art_sz, art_sz, src_dc, 0, 0, SRCCOPY);
                } else {
                    SetStretchBltMode(mem_dc, HALFTONE);
                    SetBrushOrgEx(mem_dc, 0, 0, nullptr);
                    StretchBlt(mem_dc, ax, ay, art_sz, art_sz, src_dc, 0, 0,
                        static_cast<int>(cover_art_w_), static_cast<int>(cover_art_h_), SRCCOPY);
                }
                SelectObject(src_dc, old_src);
                DeleteDC(src_dc);

                const int tx = ax + art_sz + 32;
                const int tr_right = cx + card_w - pad;
                draw_text_line(mem_dc, f_kicker, RECT{tx, ay + 6, tr_right, ay + 24},
                    tr(cfg.language, {L"PYWEL  ·  REGION", L"PYWEL  ·  REGION"}), kCodexBronze, DT_LEFT | DT_VCENTER);

                const std::wstring title_text = !diag.loading_area_title.empty()
                    ? diag.loading_area_title
                    : std::wstring(tr(cfg.language, {L"Traveling...", L"Reise..."}));
                RECT title_rc{tx, ay + 30, tr_right, ay + 106};
                SetBkMode(mem_dc, TRANSPARENT);
                SetTextColor(mem_dc, kColText);
                HGDIOBJ old_f = SelectObject(mem_dc, f_heading);
                DrawTextW(mem_dc, title_text.c_str(), -1, &title_rc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
                SelectObject(mem_dc, old_f);

                RECT rule{tx, ay + 114, tx + 96, ay + 116};
                HBRUSH rule_br = CreateSolidBrush(kCodexBronze);
                FillRect(mem_dc, &rule, rule_br);
                DeleteObject(rule_br);

                if (!diag.loading_area_desc.empty()) {
                    RECT lore_rc{tx, ay + 132, tr_right, ay + art_sz - 72};
                    SetBkMode(mem_dc, TRANSPARENT);
                    SetTextColor(mem_dc, kCodexLoreText);
                    HGDIOBJ old_lf = SelectObject(mem_dc, f_lore);
                    DrawTextW(mem_dc, diag.loading_area_desc.c_str(), -1, &lore_rc,
                        DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
                    SelectObject(mem_dc, old_lf);
                }

                cover_progress_rc_ = RECT{tx, ay + art_sz - 44, tr_right, ay + art_sz};
                cover_has_progress_rc_ = true;
                paint_progress_strip(cover_progress_rc_, kCodexCardBg, DT_LEFT, 0);
            } else if (has_art) {
                const float max_w = static_cast<float>(std::min<int>(vw - 120, static_cast<int>(cover_art_w_)));
                const float max_h = static_cast<float>(std::min<int>(vh - 200, static_cast<int>(cover_art_h_)));
                const float scale = std::min<float>(1.0f, std::min<float>(max_w / static_cast<float>(cover_art_w_), max_h / static_cast<float>(cover_art_h_)));
                const int dw = std::max<int>(240, static_cast<int>(static_cast<float>(cover_art_w_) * scale));
                const int dh = std::max<int>(135, static_cast<int>(static_cast<float>(cover_art_h_) * scale));
                const int ax = (vw - dw) / 2;
                const int ay = (vh - (dh + 76)) / 2;

                RECT art_frame{ax - 2, ay - 2, ax + dw + 2, ay + dh + 2};
                fill_round_rect(mem_dc, art_frame, 6, kCodexCardBg, kCodexBronze);

                HDC src_dc = CreateCompatibleDC(mem_dc);
                HGDIOBJ old_src = SelectObject(src_dc, cover_art_bmp_);
                if (dw == static_cast<int>(cover_art_w_) && dh == static_cast<int>(cover_art_h_)) {
                    BitBlt(mem_dc, ax, ay, dw, dh, src_dc, 0, 0, SRCCOPY);
                } else {
                    SetStretchBltMode(mem_dc, HALFTONE);
                    SetBrushOrgEx(mem_dc, 0, 0, nullptr);
                    StretchBlt(mem_dc, ax, ay, dw, dh, src_dc, 0, 0,
                        static_cast<int>(cover_art_w_), static_cast<int>(cover_art_h_), SRCCOPY);
                }
                SelectObject(src_dc, old_src);
                DeleteDC(src_dc);

                const int bar_y = ay + dh + 24;
                cover_progress_rc_ = RECT{ax, bar_y, ax + dw, bar_y + 44};
                cover_has_progress_rc_ = true;
                paint_progress_strip(cover_progress_rc_, kObsidianBg, DT_CENTER, dw / 6);
            } else {
                const int box_w = std::min<int>(540, vw - 80);
                const int box_h = 116;
                const int bx = (vw - box_w) / 2;
                const int by = (vh - box_h) / 2;
                RECT box{bx, by, bx + box_w, by + box_h};
                fill_round_rect(mem_dc, box, 12, kCodexCardBg, kCodexBronzeBorder);
                draw_text_line(mem_dc, f_heading, RECT{bx + 24, by + 16, bx + box_w - 24, by + 50},
                    L"Nax-Flow", kColText, DT_CENTER | DT_VCENTER);
                cover_progress_rc_ = RECT{bx + 24, by + 54, bx + box_w - 24, by + 98};
                cover_has_progress_rc_ = true;
                paint_progress_strip(cover_progress_rc_, kCodexCardBg, DT_CENTER, 4);
            }

            DeleteObject(f_lore);
            DeleteObject(f_heading);
            DeleteObject(f_kicker);

            cover_rendered_art_key_ = diag.loading_art_key;
            cover_rendered_title_ = diag.loading_area_title;
            cover_rendered_desc_ = diag.loading_area_desc;
            cover_rendered_lang_ = cfg.language;
            cover_scene_dirty_ = false;
        } else if (cover_has_progress_rc_) {
            // Fast path: only update the tiny progress bar strip (~480x44 px) instead of redrawing the whole screen.
            if (is_square_codex) {
                paint_progress_strip(cover_progress_rc_, kCodexCardBg, DT_LEFT, 0);
            } else if (has_art) {
                paint_progress_strip(cover_progress_rc_, kObsidianBg, DT_CENTER,
                    (cover_progress_rc_.right - cover_progress_rc_.left) / 6);
            } else {
                paint_progress_strip(cover_progress_rc_, kCodexCardBg, DT_CENTER, 4);
            }
        }

        // Blit only the dirty region reported by BeginPaint (full screen on first paint, tiny strip on progress ticks).
        const int bx = ps.rcPaint.left;
        const int by = ps.rcPaint.top;
        const int bw = ps.rcPaint.right - ps.rcPaint.left;
        const int bh = ps.rcPaint.bottom - ps.rcPaint.top;
        if (bw > 0 && bh > 0) {
            BitBlt(dc, bx, by, bw, bh, mem_dc, bx, by, SRCCOPY);
        }

        DeleteObject(f_meta);
        SelectObject(mem_dc, old_back);
        DeleteDC(mem_dc);
        EndPaint(hwnd, &ps);
        return;
    }

    HDC mem_dc = CreateCompatibleDC(dc);
    HBITMAP back_bmp = CreateCompatibleBitmap(dc, vw, vh);
    HGDIOBJ old_back = SelectObject(mem_dc, back_bmp);

    {
        HFONT f_title = CreateFontW(-15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HFONT f_sub = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

        fill_round_rect(mem_dc, rc, 12, kColHeader, kColPillActive);

        wchar_t line1[128]{};
        std::swprintf(line1, 128, L"Nax-Flow  |  %s %u/%u  (%.1fs)",
            tr(cfg.language, {L"Loading stage", L"Ladephase"}),
            cur, term,
            static_cast<double>(diag.active_load_ms) / 1000.0);

        wchar_t line2[128]{};
        std::swprintf(line2, 128, L"%s: %s  |  %s: %dx",
            tr(cfg.language, {L"Boosts", L"Boosts"}),
            diag.boosts_active ? tr(cfg.language, {L"ACTIVE", L"AKTIV"}) : tr(cfg.language, {L"IDLE", L"INAKTIV"}),
            tr(cfg.language, {L"Streaming", L"Streaming"}),
            (diag.boosts_active && cfg.boost_streaming_budgets) ? cfg.streaming_budget_scale : 1);

        draw_text_line(mem_dc, f_title, RECT{18, 12, rc.right - 18, 36}, line1, kColText, DT_LEFT | DT_VCENTER);
        draw_text_line(mem_dc, f_sub, RECT{18, 36, rc.right - 18, 56}, line2, kColMuted, DT_LEFT | DT_VCENTER);

        RECT track{18, 66, rc.right - 18, 78};
        fill_round_rect(mem_dc, track, 6, kColPillIdle, kColCardBorder);
        const int fill_w = std::max<int>(8, static_cast<int>(static_cast<float>(track.right - track.left) * pct));
        RECT bar{track.left, track.top, std::min<LONG>(track.right, track.left + fill_w), track.bottom};
        fill_round_rect(mem_dc, bar, 6, kColPillActive, kColPillActive);

        DeleteObject(f_sub);
        DeleteObject(f_title);
    }

    BitBlt(dc, 0, 0, vw, vh, mem_dc, 0, 0, SRCCOPY);
    SelectObject(mem_dc, old_back);
    DeleteObject(back_bmp);
    DeleteDC(mem_dc);
    EndPaint(hwnd, &ps);
}

void FlowOverlay::on_paint(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client{};
    GetClientRect(hwnd, &client);

    HDC mem_dc = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, client.right, client.bottom);
    HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

    FlowConfig cfg{};
    FlowDiagnostics diag{};
    {
        std::lock_guard<std::mutex> lk(mu_);
        cfg = cfg_;
        diag = diag_;
    }

    HFONT f_title = CreateFontW(-18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT f_sec = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT f_body = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT f_bold = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    // Full canvas
    HBRUSH bg_br = CreateSolidBrush(kColBg);
    FillRect(mem_dc, &client, bg_br);
    DeleteObject(bg_br);

    hits_.clear();

    // Header bar
    RECT hdr{0, 0, client.right, kHeaderHeight};
    HBRUSH hdr_br = CreateSolidBrush(kColHeader);
    FillRect(mem_dc, &hdr, hdr_br);
    DeleteObject(hdr_br);
    hits_.push_back({RECT{0, 0, client.right - 210, kHeaderHeight}, HitKind::HeaderDrag, 0});

    wchar_t title_buf[64]{};
    std::swprintf(title_buf, 64, L"Nax-Flow  %s", kFlowVersionW);
    draw_text_line(mem_dc, f_title, RECT{18, 0, 260, kHeaderHeight}, title_buf, kColText, DT_LEFT | DT_VCENTER);

    // Header buttons: Enabled pill, EN/DE, Reset, X
    RECT btn_en{client.right - 208, 12, client.right - 134, 40};
    fill_round_rect(mem_dc, btn_en, 8, cfg.enabled ? kColEmeraldBg : kColMutedBg, cfg.enabled ? kColEmerald : kColCardBorder);
    draw_text_line(mem_dc, f_bold, btn_en,
        cfg.enabled ? tr(cfg.language, {L"ACTIVE", L"AKTIV"}) : tr(cfg.language, {L"PAUSED", L"PAUSE"}),
        cfg.enabled ? kColEmerald : kColMuted, DT_CENTER | DT_VCENTER);
    hits_.push_back({btn_en, HitKind::EnabledBtn, 0});

    RECT btn_lang{client.right - 126, 12, client.right - 88, 40};
    fill_round_rect(mem_dc, btn_lang, 8, kColPillIdle, kColCardBorder);
    draw_text_line(mem_dc, f_bold, btn_lang, (cfg.language == UiLanguage::German) ? L"DE" : L"EN", kColText, DT_CENTER | DT_VCENTER);
    hits_.push_back({btn_lang, HitKind::LangBtn, 0});

    RECT btn_rst{client.right - 80, 12, client.right - 44, 40};
    fill_round_rect(mem_dc, btn_rst, 8, kColPillIdle, kColCardBorder);
    draw_text_line(mem_dc, f_bold, btn_rst, tr(cfg.language, {L"Rst", L"Std"}), kColMuted, DT_CENTER | DT_VCENTER);
    hits_.push_back({btn_rst, HitKind::ResetBtn, 0});

    RECT btn_x{client.right - 36, 12, client.right - 12, 40};
    fill_round_rect(mem_dc, btn_x, 8, kColPillIdle, kColCardBorder);
    draw_text_line(mem_dc, f_bold, btn_x, L"X", kColText, DT_CENTER | DT_VCENTER);
    hits_.push_back({btn_x, HitKind::CloseBtn, 0});

    // Clip scrollable body
    SaveDC(mem_dc);
    IntersectClipRect(mem_dc, 0, kHeaderHeight, client.right, client.bottom);

    const int viewport_h = std::max(1, static_cast<int>(client.bottom - kHeaderHeight));
    max_scroll_y_ = std::max(0, kTotalContentHeight - viewport_h);
    scroll_y_ = std::clamp(scroll_y_, 0, max_scroll_y_);

    int y = kHeaderHeight + 12 - scroll_y_;
    const int x0 = 14;
    const int w = client.right - ((max_scroll_y_ > 0) ? 38 : 28);

    auto push_body_hit = [&](const RECT& rc, HitKind kind, int id) {
        RECT clamped{
            rc.left,
            std::max<LONG>(rc.top, kHeaderHeight),
            rc.right,
            std::min<LONG>(rc.bottom, client.bottom),
        };
        if (clamped.left < clamped.right && clamped.top < clamped.bottom) {
            hits_.push_back({clamped, kind, id});
        }
    };

    auto draw_toggle_row = [&](int& cy, int id, const wchar_t* label, const wchar_t* sub, bool val) {
        RECT row{x0 + 12, cy, x0 + w - 12, cy + 32};
        draw_text_line(mem_dc, f_bold, RECT{row.left, row.top, row.right - 74, row.top + 18}, label, kColText, DT_LEFT | DT_VCENTER);
        if (sub && sub[0]) {
            draw_text_line(mem_dc, f_body, RECT{row.left, row.top + 16, row.right - 74, row.top + 32}, sub, kColMuted, DT_LEFT | DT_VCENTER);
        }
        RECT chip{row.right - 64, row.top + 4, row.right, row.top + 28};
        fill_round_rect(mem_dc, chip, 8, val ? kColEmeraldBg : kColPillIdle, val ? kColEmerald : kColCardBorder);
        draw_text_line(mem_dc, f_bold, chip,
            val ? tr(cfg.language, {L"ON", L"AN"}) : tr(cfg.language, {L"OFF", L"AUS"}),
            val ? kColEmerald : kColMuted, DT_CENTER | DT_VCENTER);
        push_body_hit(chip, HitKind::ToggleChip, id);
        cy += 38;
    };

    // Card 1: Live Status
    {
        RECT card{x0, y, x0 + w, y + 132};
        fill_round_rect(mem_dc, card, 10, kColCard, kColCardBorder);
        draw_text_line(mem_dc, f_sec, RECT{x0 + 14, y + 10, x0 + w - 14, y + 26},
            tr(cfg.language, {L"LIVE STATUS (ZERO-PATCH)", L"LIVE-STATUS (ZERO-PATCH)"}), kColPillActive, DT_LEFT | DT_VCENTER);

        const bool de = (cfg.language == UiLanguage::German);
        wchar_t s1[160]{};
        std::swprintf(s1, 160,
            de ? L"Symbole: %u/%u  |  Worker-Limit: %d (%uT)  |  Streaming: %dx"
               : L"Symbols: %u/%u  |  Worker Limit: %d (%uT)  |  Streaming: %dx",
            diag.resolved_symbols, diag.total_symbols,
            diag.applied_task_workers, diag.logical_cpus,
            cfg.boost_streaming_budgets ? cfg.streaming_budget_scale : 1);
        draw_text_line(mem_dc, f_body, RECT{x0 + 14, y + 32, x0 + w - 14, y + 50}, s1, kColText, DT_LEFT | DT_VCENTER);

        const wchar_t* prewarm_state = diag.prewarm_running
            ? (de ? L"aktiv" : L"running")
            : (diag.prewarm_done ? (de ? L"fertig" : L"done") : (de ? L"bereit" : L"idle"));
        wchar_t s2[160]{};
        std::swprintf(s2, 160,
            de ? L"Prewarm: %s (%u Dateien, %.0f MB, %llu ms)  |  Letztes Laden: %.2fs (%u)"
               : L"Prewarm: %s (%u files, %.0f MB, %llu ms)  |  Last Load: %.2fs (%u)",
            prewarm_state,
            diag.prewarm_files,
            static_cast<double>(diag.prewarm_bytes) / (1024.0 * 1024.0),
            static_cast<unsigned long long>(diag.prewarm_ms),
            static_cast<double>(diag.last_load_ms) / 1000.0,
            diag.total_loads);
        draw_text_line(mem_dc, f_body, RECT{x0 + 14, y + 54, x0 + w - 14, y + 72}, s2, kColMuted, DT_LEFT | DT_VCENTER);

        wchar_t s3[160]{};
        std::swprintf(s3, 160,
            de ? L"Startvideos überspr.: %u (%.1f MB)  |  Phasen-Pausen: %u  |  mfplat: %s"
               : L"Startup Movies Skipped: %u (%.1f MB)  |  Phase Waits Skipped: %u  |  mfplat: %s",
            diag.skipped_startup_videos,
            static_cast<double>(diag.skipped_video_bytes) / (1024.0 * 1024.0),
            diag.phase_waits_skipped,
            diag.mfplat_proxy_active ? (de ? L"AN" : L"ON") : (de ? L"AUS" : L"OFF"));
        draw_text_line(mem_dc, f_body, RECT{x0 + 14, y + 76, x0 + w - 14, y + 94}, s3, kColMuted, DT_LEFT | DT_VCENTER);

        const wchar_t* st_ready = de ? L"BEREIT" : L"READY";
        const wchar_t* st_active = de ? L"AKTIV" : L"ACTIVE";
        const wchar_t* st_na = de ? L"N/V" : L"N/A";
        wchar_t s4[192]{};
        std::swprintf(s4, 192,
            de ? L"Seq-Tempo: %u (%s)  |  PSO-Timer: %s  |  Dialog-FF: %s"
               : L"Seq Accel: %u (%s)  |  PSO Hold: %s  |  Dialogue FF: %s",
            diag.loading_sequences_accelerated,
            diag.seq_speed_offsets_verified ? st_ready : st_na,
            diag.pso_hold_resolved ? st_ready : st_na,
            !diag.dialogue_ff_verified ? st_na : (diag.dialogue_ff_applied ? st_active : st_ready));
        draw_text_line(mem_dc, f_body, RECT{x0 + 14, y + 98, x0 + w - 14, y + 116}, s4, kColMuted, DT_LEFT | DT_VCENTER);

        y += 144;
    }

    // Card 1.5: Dialogue & Cutscene Fast-Forward
    {
        const int card_h = 110;
        RECT card{x0, y, x0 + w, y + card_h};
        fill_round_rect(mem_dc, card, 10, kColCard, kColCardBorder);
        draw_text_line(mem_dc, f_sec, RECT{x0 + 14, y + 10, x0 + w - 14, y + 26},
            tr(cfg.language, {L"DIALOGUE & CUTSCENE FAST-FORWARD", L"DIALOG- & ZWISCHENSEQUENZ-VORLAUF"}), kColPillActive, DT_LEFT | DT_VCENTER);

        int cy = y + 32;
        draw_toggle_row(cy, 16,
            tr(cfg.language, {L"Fast Dialogue / Cutscene Forward", L"Schneller Dialog- / Cutscene-Vorlauf"}),
            tr(cfg.language, {L"Boosts native hold Fast-Forward speed (auto-restored outside dialogues)", L"Erhöht das Vorspul-Tempo in Dialogen & Cutscenes (auto-wiederhergestellt)"}),
            cfg.fast_dialogue_forward);

        draw_text_line(mem_dc, f_bold, RECT{x0 + 14, cy, x0 + 178, cy + 26},
            tr(cfg.language, {L"Fast-Forward Speed", L"Vorlauf-Tempo"}), kColText, DT_LEFT | DT_VCENTER);
        static constexpr int kFfChoices[6] = {4, 6, 8, 12, 16, 20};
        static constexpr const wchar_t* kFfLabels[6] = {L"4x", L"6x", L"8x", L"12x", L"16x", L"20x"};
        int px = x0 + 184;
        for (int i = 0; i < 6; ++i) {
            RECT p{px, cy, px + 48, cy + 26};
            const bool active = (cfg.dialogue_fast_forward_speed == kFfChoices[i]);
            fill_round_rect(mem_dc, p, 7, active ? kColPillActive : kColPillIdle, active ? kColPillActive : kColCardBorder);
            draw_text_line(mem_dc, f_bold, p, kFfLabels[i], active ? kColDarkText : kColText, DT_CENTER | DT_VCENTER);
            push_body_hit(p, HitKind::DialogueSpeedPill, kFfChoices[i]);
            px += 55;
        }

        y += card_h + 12;
    }

    // Card 2: Startup
    {
        const int card_h = kCardStartupH;
        RECT card{x0, y, x0 + w, y + card_h};
        fill_round_rect(mem_dc, card, 10, kColCard, kColCardBorder);
        draw_text_line(mem_dc, f_sec, RECT{x0 + 14, y + 10, x0 + w - 14, y + 26},
            tr(cfg.language, {L"STARTUP", L"SPIELSTART"}), kColPillActive, DT_LEFT | DT_VCENTER);

        int cy = y + 32;
        draw_toggle_row(cy, 11,
            tr(cfg.language, {L"Skip Startup Cinematics", L"Start-Logos überspringen"}),
            diag.mfplat_proxy_active
                ? tr(cfg.language, {L"Replaces unskippable intro videos via zero-patch mfplat.dll proxy", L"Ersetzt Start-Logos per Zero-Patch-mfplat.dll-Proxy"})
                : tr(cfg.language, {L"Requires mfplat.dll proxy beside NaxFlow.asi in bin64", L"Benötigt mfplat.dll neben NaxFlow.asi in bin64"}),
            cfg.skip_startup_cinematics);
        draw_toggle_row(cy, 3,
            tr(cfg.language, {L"Suppress Splash Window", L"Splash-Fenster ausblenden"}),
            tr(cfg.language, {L"Hide startup splash windows cleanly via Win32", L"Blendet Splash-Fenster über Win32 aus"}),
            cfg.hide_launcher_splash);
        draw_toggle_row(cy, 4,
            tr(cfg.language, {L"Preload Archive Headers", L"Archiv-Header vorladen"}),
            tr(cfg.language, {L"Sequentially read meta, 0.pamt, PSO, and .paz headers in background", L"Liest meta, 0.pamt, PSO und .paz-Header im Hintergrund vor"}),
            cfg.asset_prewarm);

        // WorkerThreadLimit pills (next launch)
        draw_text_line(mem_dc, f_bold, RECT{x0 + 14, cy, x0 + 178, cy + 26},
            tr(cfg.language, {L"Worker Limit (restart)", L"Worker-Limit (Neustart)"}), kColText, DT_LEFT | DT_VCENTER);
        static constexpr int kTwChoices[6] = {-1, 0, 6, 8, 10, 12};
        const wchar_t* tw_labels[6] = {
            tr(cfg.language, {L"Def", L"Std"}),
            L"Auto", L"6", L"8", L"10", L"12"
        };
        int px = x0 + 184;
        for (int i = 0; i < 6; ++i) {
            const int pw = (i <= 1) ? 54 : 42;
            RECT p{px, cy, px + pw, cy + 26};
            const bool active = (cfg.task_workers == kTwChoices[i]);
            fill_round_rect(mem_dc, p, 7, active ? kColPillActive : kColPillIdle, active ? kColPillActive : kColCardBorder);
            draw_text_line(mem_dc, f_bold, p, tw_labels[i], active ? kColDarkText : kColText, DT_CENTER | DT_VCENTER);
            push_body_hit(p, HitKind::TaskWorkersPill, kTwChoices[i]);
            px += pw + 7;
        }

        y += card_h + 12;
    }

    // Card 3: Loading Boosts
    {
        const int card_h = kCardBoostsH;
        RECT card{x0, y, x0 + w, y + card_h};
        fill_round_rect(mem_dc, card, 10, kColCard, kColCardBorder);
        draw_text_line(mem_dc, f_sec, RECT{x0 + 14, y + 10, x0 + w - 14, y + 26},
            tr(cfg.language, {L"LOADING BOOSTS (LIVE, AUTO-RESTORED)", L"LADE-BOOSTS (LIVE, AUTO-WIEDERHERSTELLUNG)"}), kColPillActive, DT_LEFT | DT_VCENTER);

        int cy = y + 32;
        draw_toggle_row(cy, 12,
            tr(cfg.language, {L"Skip Post-Load Sequence Wait", L"Nachlade-Sequenz-Pause überspringen"}),
            tr(cfg.language, {L"Skips post-load sequence wait at stage 21 after terrain finishes (zero-patch)", L"Überspringt Nachlade-Sequenz-Pause in Stufe 21 nach Terrain-Laden"}),
            cfg.skip_phase_waits);
        wchar_t seq_label[64]{};
        std::swprintf(seq_label, 64, L"%s (%dx)",
            tr(cfg.language, {L"Fast Loading Sequence", L"Schnelle Lade-Sequenz"}),
            cfg.loading_sequence_speed);
        draw_toggle_row(cy, 15,
            seq_label,
            tr(cfg.language, {L"Accelerates Stage 4/10/22 loading sequences (sitting, portal, matrix walk)", L"Beschleunigt Lade-Sequenzen in Stufe 4/10/22 (Sitzen, Portal, Matrix)"}),
            cfg.fast_loading_sequence);
        draw_toggle_row(cy, 13,
            tr(cfg.language, {L"Skip Pass 1 Terrain Wait", L"Pass-1-Terrain-Wartezeit überspringen"}),
            tr(cfg.language, {L"Experimental (OFF by default): skip Pass 1 terrain wait on 2-pass loads", L"Experimentell (Standard AUS): überspringt Pass-1-Terrain-Wartezeit"}),
            cfg.skip_pass1_terrain_wait);
        draw_toggle_row(cy, 14,
            tr(cfg.language, {L"Fast Stage 22 PSO Hold", L"Schneller Stufe-22-PSO-Timer"}),
            tr(cfg.language, {L"Lowers 2.0s PSO progress-bar hold to 0.05s during loads (auto-restored)", L"Senkt 2.0s PSO-Balken-Timer beim Laden auf 0.05s (auto-wiederhergestellt)"}),
            cfg.fast_pso_hold);
        draw_toggle_row(cy, 6,
            tr(cfg.language, {L"Boost Streaming Budgets", L"Streaming-Budgets erhöhen"}),
            tr(cfg.language, {L"Lift Static Mesh, Texture, and Actor streaming caps while loading", L"Hebt Mesh-, Textur- und Actor-Limits beim Laden an"}),
            cfg.boost_streaming_budgets);
        draw_toggle_row(cy, 7,
            tr(cfg.language, {L"Unthrottled Actor Login", L"Ungebremster Actor-Login"}),
            tr(cfg.language, {L"Complete logging-in actors every frame during loads", L"Schließt einloggende Actors pro Frame beim Laden ab"}),
            cfg.actor_login_per_frame);

        draw_text_line(mem_dc, f_bold, RECT{x0 + 14, cy, x0 + 178, cy + 26},
            tr(cfg.language, {L"Streaming Scale", L"Streaming-Faktor"}), kColText, DT_LEFT | DT_VCENTER);
        static constexpr int kScaleChoices[5] = {4, 8, 16, 32, 64};
        static constexpr const wchar_t* kScaleLabels[5] = {L"4x", L"8x", L"16x", L"32x", L"64x"};
        int px = x0 + 184;
        for (int i = 0; i < 5; ++i) {
            RECT p{px, cy, px + 54, cy + 26};
            const bool active = (cfg.streaming_budget_scale == kScaleChoices[i]);
            fill_round_rect(mem_dc, p, 7, active ? kColPillActive : kColPillIdle, active ? kColPillActive : kColCardBorder);
            draw_text_line(mem_dc, f_bold, p, kScaleLabels[i], active ? kColDarkText : kColText, DT_CENTER | DT_VCENTER);
            push_body_hit(p, HitKind::StreamScalePill, kScaleChoices[i]);
            px += 62;
        }

        y += card_h + 12;
    }

    // Card 4: Loading UI & Hotkeys
    {
        const int card_h = 262;
        RECT card{x0, y, x0 + w, y + card_h};
        fill_round_rect(mem_dc, card, 10, kColCard, kColCardBorder);
        draw_text_line(mem_dc, f_sec, RECT{x0 + 14, y + 10, x0 + w - 14, y + 26},
            tr(cfg.language, {L"LOADING UI & HOTKEYS", L"LADE-UI & TASTENKÜRZEL"}), kColPillActive, DT_LEFT | DT_VCENTER);

        int cy = y + 32;
        draw_toggle_row(cy, 17,
            tr(cfg.language, {L"Area Artwork Loading Cover", L"Regions-Artwork-Ladebildschirm"}),
            tr(cfg.language, {L"Fullscreen dark codex cover with current region art (hides 20x animation)", L"Vollbild-Kodex-Ladebildschirm mit Regions-Artwork (verdeckt 20x-Animation)"}),
            cfg.loading_artwork_cover);
        draw_toggle_row(cy, 8,
            tr(cfg.language, {L"Show Loading Progress Banner", L"Ladefortschritt-Banner anzeigen"}),
            tr(cfg.language, {L"Zero-DX12-hook Dark-Mode progress bar during loads", L"Dark-Mode-Fortschrittsbalken ohne DX12-Hook"}),
            cfg.show_loading_cover);
        draw_toggle_row(cy, 9,
            tr(cfg.language, {L"Ready Chime Sound", L"Bereit-Signalton"}),
            tr(cfg.language, {L"Play a subtle chime when a save finishes loading", L"Spielt einen kurzen Ton nach Abschluss des Ladens"}),
            cfg.ready_sound);
        draw_toggle_row(cy, 10,
            tr(cfg.language, {L"Flash Taskbar When Ready", L"Taskleiste blinken wenn bereit"}),
            tr(cfg.language, {L"Flash the taskbar icon if the game finishes loading unfocused", L"Blinkt in der Taskleiste, wenn das Spiel im Hintergrund fertig lädt"}),
            cfg.flash_when_ready);

        // Hotkey rows
        auto draw_hk = [&](int slot, const wchar_t* label, uint32_t vk) {
            RECT row{x0 + 14, cy, x0 + w - 14, cy + 28};
            draw_text_line(mem_dc, f_bold, RECT{row.left, row.top, row.right - 130, row.bottom}, label, kColText, DT_LEFT | DT_VCENTER);
            RECT btn{row.right - 122, row.top, row.right, row.bottom};
            const bool cap = (capture_hotkey_slot_ == slot);
            fill_round_rect(mem_dc, btn, 7, cap ? kColPillActive : kColPillIdle, cap ? kColPillActive : kColCardBorder);
            std::wstring ktxt;
            if (cap) {
                const uint32_t mods = nax::hk::current_sync_modifiers();
                ktxt = ((mods & nax::hk::kModMask) != 0u)
                    ? nax::hk::format_capture_prompt_w(mods)
                    : std::wstring(tr(cfg.language, {L"Press key...", L"Taste drücken..."}));
            } else if (vk == 0u) {
                ktxt = tr(cfg.language, {L"None", L"Keine"});
            } else {
                ktxt = hotkey_name_w(vk);
            }
            draw_text_line(mem_dc, f_bold, btn, ktxt.c_str(), cap ? kColDarkText : kColText, DT_CENTER | DT_VCENTER);
            push_body_hit(btn, HitKind::HotkeyRow, slot);
            cy += 34;
        };
        draw_hk(0, tr(cfg.language, {L"Menu Hotkey", L"Menü-Taste"}), cfg.hotkey_menu);
        draw_hk(1, tr(cfg.language, {L"Master Toggle Hotkey", L"Umschalt-Taste"}), cfg.hotkey_toggle);

        y += card_h + 16;
    }

    const int total_content_h = (y + scroll_y_) - kHeaderHeight;
    max_scroll_y_ = std::max(0, total_content_h - viewport_h);

    RestoreDC(mem_dc, -1);

    // Visible scrollbar on the right edge when content overflows the viewport.
    if (max_scroll_y_ > 0 && total_content_h > viewport_h) {
        const int track_top = kHeaderHeight + 10;
        const int track_bottom = client.bottom - 18;
        const int track_h = std::max(1, track_bottom - track_top);
        const int thumb_h = std::clamp((track_h * viewport_h) / total_content_h, 36, track_h);
        const int max_thumb_travel = std::max(1, track_h - thumb_h);
        const int clamped_scroll = std::clamp(scroll_y_, 0, max_scroll_y_);
        const int thumb_top = track_top + (max_thumb_travel * clamped_scroll) / max_scroll_y_;

        scrollbar_track_top_ = track_top;
        scrollbar_track_h_ = track_h;
        scrollbar_thumb_h_ = thumb_h;

        RECT track_rc{client.right - 14, track_top, client.right - 8, track_bottom};
        fill_round_rect(mem_dc, track_rc, 6, kColHeader, kColCardBorder);
        RECT thumb_rc{client.right - 14, thumb_top, client.right - 8, thumb_top + thumb_h};
        const COLORREF thumb_col = dragging_scrollbar_ ? kColPillActive : kColMuted;
        fill_round_rect(mem_dc, thumb_rc, 6, thumb_col, thumb_col);

        hits_.push_back({RECT{client.right - 18, track_top, client.right - 6, track_bottom}, HitKind::ScrollbarTrack, thumb_top});
    } else {
        scrollbar_track_top_ = 0;
        scrollbar_track_h_ = 0;
        scrollbar_thumb_h_ = 0;
    }

    // Subtle bottom-right resize grip.
    {
        HPEN grip_pen = CreatePen(PS_SOLID, 1, kColMuted);
        HGDIOBJ old_gp = SelectObject(mem_dc, grip_pen);
        for (int i = 0; i < 3; ++i) {
            const int d = 4 + i * 3;
            MoveToEx(mem_dc, client.right - 3 - d, client.bottom - 3, nullptr);
            LineTo(mem_dc, client.right - 3, client.bottom - 3 - d);
        }
        SelectObject(mem_dc, old_gp);
        DeleteObject(grip_pen);
    }

    // Outer border
    HPEN border_pen = CreatePen(PS_SOLID, 1, kColCardBorder);
    HGDIOBJ old_p = SelectObject(mem_dc, border_pen);
    HGDIOBJ old_b = SelectObject(mem_dc, GetStockObject(NULL_BRUSH));
    Rectangle(mem_dc, 0, 0, client.right, client.bottom);
    SelectObject(mem_dc, old_b);
    SelectObject(mem_dc, old_p);
    DeleteObject(border_pen);

    BitBlt(dc, 0, 0, client.right, client.bottom, mem_dc, 0, 0, SRCCOPY);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(mem_dc);
    DeleteObject(f_bold);
    DeleteObject(f_body);
    DeleteObject(f_sec);
    DeleteObject(f_title);
    EndPaint(hwnd, &ps);
}

void FlowOverlay::on_mouse_down(HWND hwnd, int x, int y) {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (!point_in_rect(it->rc, x, y)) {
            continue;
        }
        switch (it->kind) {
            case HitKind::HeaderDrag: {
                RECT wr{};
                GetWindowRect(hwnd, &wr);
                POINT pt{x, y};
                ClientToScreen(hwnd, &pt);
                dragging_window_ = true;
                drag_offset_.x = pt.x - wr.left;
                drag_offset_.y = pt.y - wr.top;
                SetCapture(hwnd);
                return;
            }
            case HitKind::CloseBtn:
                toggle_visibility();
                return;
            case HitKind::LangBtn:
                edit_and_commit([](FlowConfig& c) {
                    c.language = (c.language == UiLanguage::English) ? UiLanguage::German : UiLanguage::English;
                }, true, true);
                return;
            case HitKind::EnabledBtn:
                edit_and_commit([](FlowConfig& c) { c.enabled = !c.enabled; }, true, true);
                return;
            case HitKind::ResetBtn:
                edit_and_commit([](FlowConfig& c) {
                    const UiLanguage keep_lang = c.language;
                    c = default_config();
                    c.language = keep_lang;
                }, true, true);
                return;
            case HitKind::ToggleChip: {
                const int id = it->id;
                edit_and_commit([id](FlowConfig& c) {
                    switch (id) {
                        case 3:  c.hide_launcher_splash = !c.hide_launcher_splash; break;
                        case 4:  c.asset_prewarm = !c.asset_prewarm; break;
                        case 6:  c.boost_streaming_budgets = !c.boost_streaming_budgets; break;
                        case 7:  c.actor_login_per_frame = !c.actor_login_per_frame; break;
                        case 8:  c.show_loading_cover = !c.show_loading_cover; break;
                        case 9:  c.ready_sound = !c.ready_sound; break;
                        case 10: c.flash_when_ready = !c.flash_when_ready; break;
                        case 11: c.skip_startup_cinematics = !c.skip_startup_cinematics; break;
                        case 12: c.skip_phase_waits = !c.skip_phase_waits; break;
                        case 13: c.skip_pass1_terrain_wait = !c.skip_pass1_terrain_wait; break;
                        case 14: c.fast_pso_hold = !c.fast_pso_hold; break;
                        case 15: c.fast_loading_sequence = !c.fast_loading_sequence; break;
                        case 16: c.fast_dialogue_forward = !c.fast_dialogue_forward; break;
                        case 17: c.loading_artwork_cover = !c.loading_artwork_cover; break;
                        default: break;
                    }
                }, true, true);
                return;
            }
            case HitKind::ScrollbarTrack: {
                if (max_scroll_y_ <= 0 || scrollbar_track_h_ <= scrollbar_thumb_h_) {
                    return;
                }
                const int thumb_top = it->id;
                if (y >= thumb_top && y < thumb_top + scrollbar_thumb_h_) {
                    scrollbar_drag_offset_y_ = y - thumb_top;
                } else {
                    scrollbar_drag_offset_y_ = scrollbar_thumb_h_ / 2;
                    const int max_travel = std::max(1, scrollbar_track_h_ - scrollbar_thumb_h_);
                    const int desired_top = std::clamp(y - scrollbar_drag_offset_y_ - scrollbar_track_top_, 0, max_travel);
                    scroll_y_ = (desired_top * max_scroll_y_) / max_travel;
                }
                dragging_scrollbar_ = true;
                SetCapture(hwnd);
                clamp_scroll(hwnd);
                return;
            }
            case HitKind::TaskWorkersPill: {
                const int tw = it->id;
                edit_and_commit([tw](FlowConfig& c) { c.task_workers = tw; }, true, true);
                return;
            }
            case HitKind::StreamScalePill: {
                const int sc = it->id;
                edit_and_commit([sc](FlowConfig& c) { c.streaming_budget_scale = sc; }, true, true);
                return;
            }
            case HitKind::DialogueSpeedPill: {
                const int sp = it->id;
                edit_and_commit([sp](FlowConfig& c) { c.dialogue_fast_forward_speed = sp; }, true, true);
                return;
            }
            case HitKind::HotkeyRow:
                capture_hotkey_slot_ = it->id;
                capturing_hotkey_.store(true, std::memory_order_release);
                InvalidateRect(hwnd, nullptr, FALSE);
                return;
            default:
                break;
        }
    }
}

void FlowOverlay::on_mouse_move(HWND hwnd, int x, int y) {
    if (dragging_scrollbar_) {
        if (max_scroll_y_ > 0 && scrollbar_track_h_ > scrollbar_thumb_h_) {
            const int max_travel = std::max(1, scrollbar_track_h_ - scrollbar_thumb_h_);
            const int desired_top = std::clamp(y - scrollbar_drag_offset_y_ - scrollbar_track_top_, 0, max_travel);
            scroll_y_ = (desired_top * max_scroll_y_) / max_travel;
            clamp_scroll(hwnd);
        }
        return;
    }
    if (!dragging_window_) {
        return;
    }
    POINT pt{x, y};
    ClientToScreen(hwnd, &pt);
    SetWindowPos(hwnd, HWND_TOPMOST, pt.x - drag_offset_.x, pt.y - drag_offset_.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
}

void FlowOverlay::on_mouse_up(HWND hwnd) {
    if (dragging_scrollbar_) {
        dragging_scrollbar_ = false;
        ReleaseCapture();
        if (hwnd && IsWindow(hwnd)) {
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return;
    }
    if (dragging_window_) {
        dragging_window_ = false;
        ReleaseCapture();
    }
}

void FlowOverlay::on_mouse_wheel(HWND hwnd, int delta) {
    scroll_y_ -= (delta / WHEEL_DELTA) * 36;
    clamp_scroll(hwnd);
}

void FlowOverlay::on_key_down(HWND hwnd, WPARAM wp) {
    const uint32_t vk = static_cast<uint32_t>(wp);
    if (capture_hotkey_slot_ >= 0) {
        if (nax::hk::is_modifier_vk(vk)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
        if (vk == VK_ESCAPE) {
            capture_hotkey_slot_ = -1;
            capturing_hotkey_.store(false, std::memory_order_release);
            last_capture_end_ms_.store(GetTickCount64(), std::memory_order_release);
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
        const uint32_t mods = nax::hk::current_sync_modifiers();
        const int slot = capture_hotkey_slot_;
        if (slot == 1 && mods == 0u && (vk == VK_BACK || vk == VK_DELETE)) {
            capture_hotkey_slot_ = -1;
            capturing_hotkey_.store(false, std::memory_order_release);
            last_capture_end_ms_.store(GetTickCount64(), std::memory_order_release);
            edit_and_commit([](FlowConfig& c) { c.hotkey_toggle = 0; }, true, true);
            return;
        }
        const uint32_t chord = nax::hk::make_chord(vk, mods);
        if (is_safe_hotkey_vk(chord) && (slot != 0 || chord != 0u)) {
            capture_hotkey_slot_ = -1;
            capturing_hotkey_.store(false, std::memory_order_release);
            last_capture_end_ms_.store(GetTickCount64(), std::memory_order_release);
            edit_and_commit([slot, chord](FlowConfig& c) {
                if (slot == 0) {
                    c.hotkey_menu = chord;
                    if (c.hotkey_toggle == chord) {
                        c.hotkey_toggle = 0;
                    }
                } else {
                    if (chord != c.hotkey_menu) {
                        c.hotkey_toggle = chord;
                    }
                }
            }, true, true);
        }
        return;
    }

    if (vk == VK_ESCAPE) {
        toggle_visibility();
    }
}

} // namespace nax::flow
