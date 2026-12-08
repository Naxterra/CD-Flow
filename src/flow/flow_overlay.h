#pragma once

#include "flow_config.h"
#include "flow_model.h"
#include "flow_paz_art.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace nax::flow {

class FlowOverlay {
public:
    bool start(HMODULE module_handle, const FlowConfig& initial_cfg, std::wstring ini_path, PazArtArchive* art_archive = nullptr);
    void stop();

    void toggle_visibility();
    bool is_visible() const noexcept;
    void show_status_toast(const std::wstring& text, bool active_accent);
    bool has_pending_config_activity() const noexcept;
    bool consume_config_update(FlowConfig& out_cfg);
    void try_sync_external_config(const FlowConfig& cfg);
    void update_diagnostics(const FlowDiagnostics& diag, HWND game_hwnd);

private:
    enum class HitKind : int {
        None = 0,
        HeaderDrag,
        CloseBtn,
        LangBtn,
        EnabledBtn,
        ResetBtn,
        ToggleChip,
        TaskWorkersPill,
        StreamScalePill,
        DialogueSpeedPill,
        HotkeyRow,
        ScrollbarTrack,
    };

    struct HitRect {
        RECT rc{};
        HitKind kind = HitKind::None;
        int id = 0;
    };

    static DWORD WINAPI ui_thread_proc(LPVOID param);
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK toast_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK cover_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_toast_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_cover_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void on_paint(HWND hwnd);
    void on_toast_paint(HWND hwnd);
    void on_cover_paint(HWND hwnd);
    void on_mouse_down(HWND hwnd, int x, int y);
    void on_mouse_move(HWND hwnd, int x, int y);
    void on_mouse_up(HWND hwnd);
    void on_mouse_wheel(HWND hwnd, int delta);
    void on_key_down(HWND hwnd, WPARAM vk);

    void position_window(HWND hwnd);
    void position_toast_window(HWND hwnd);
    void update_cover_window();
    void ensure_cover_art_loaded(const std::string& art_key);
    void release_cover_art_bitmap() noexcept;
    void release_cover_backbuffer() noexcept;
    void clamp_scroll(HWND hwnd) noexcept;
    void commit_edit(bool save_now, bool play_sound);

    template <typename Fn>
    void edit_and_commit(Fn&& mutator, bool save_now, bool play_sound) {
        FlowConfig copy{};
        bool audio = true;
        {
            std::lock_guard<std::mutex> lk(mu_);
            mutator(cfg_);
            clamp_config(cfg_);
            cfg_dirty_for_worker_ = true;
            pending_save_ = true;
            copy = cfg_;
            audio = cfg_.audio_feedback;
        }
        finish_commit_unlocked(copy, save_now, play_sound, audio);
    }
    void finish_commit_unlocked(const FlowConfig& copy, bool save_now, bool play_sound, bool audio);

    HMODULE module_ = nullptr;
    PazArtArchive* art_archive_ = nullptr;
    HANDLE thread_ = nullptr;
    std::atomic<DWORD> thread_id_{0};
    std::atomic<HWND> hwnd_{nullptr};
    std::atomic<HWND> toast_hwnd_{nullptr};
    std::atomic<HWND> cover_hwnd_{nullptr};
    std::wstring ini_path_;
    std::atomic<bool> running_{false};
    std::atomic<bool> visible_{false};
    std::atomic<bool> capturing_hotkey_{false};
    std::atomic<uint64_t> last_capture_end_ms_{0};

    mutable std::mutex mu_;
    FlowConfig cfg_{};
    FlowDiagnostics diag_{};
    HWND game_hwnd_ = nullptr;
    std::wstring toast_text_;
    bool toast_active_accent_ = true;
    bool cfg_dirty_for_worker_ = false;
    bool pending_save_ = false;

    int panel_width_ = 560;
    int panel_height_ = 680;
    bool has_positioned_ = false;
    int scroll_y_ = 0;
    int max_scroll_y_ = 0;
    int capture_hotkey_slot_ = -1; // 0 = menu, 1 = toggle
    bool dragging_window_ = false;
    bool dragging_scrollbar_ = false;
    int scrollbar_track_top_ = 0;
    int scrollbar_track_h_ = 0;
    int scrollbar_thumb_h_ = 0;
    int scrollbar_drag_offset_y_ = 0;
    POINT drag_offset_{};
    std::vector<HitRect> hits_;

    // UI-thread-only cached bitmap and persistent backbuffer for the fullscreen codex loading cover.
    HBITMAP cover_art_bmp_ = nullptr;
    std::string cover_art_key_;
    uint32_t cover_art_w_ = 0;
    uint32_t cover_art_h_ = 0;
    bool cover_fullscreen_mode_ = false;

    HBITMAP cover_back_bmp_ = nullptr;
    int cover_back_w_ = 0;
    int cover_back_h_ = 0;
    bool cover_scene_dirty_ = true;
    std::string cover_rendered_art_key_;
    std::wstring cover_rendered_title_;
    std::wstring cover_rendered_desc_;
    UiLanguage cover_rendered_lang_ = UiLanguage::English;
    RECT cover_progress_rc_{};
    bool cover_has_progress_rc_ = false;

    int last_cover_x_ = 0;
    int last_cover_y_ = 0;
    int last_cover_w_ = 0;
    int last_cover_h_ = 0;
    HWND last_cover_z_ = nullptr;
    bool last_cover_pos_valid_ = false;
    uint8_t last_cover_stage_ = 0xFF;
    uint64_t last_cover_quarter_sec_ = 0xFFFFFFFFFFFFFFFFull;
};

} // namespace nax::flow
