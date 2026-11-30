#pragma once

#include "../audio/wasapi_audio.hpp"
#include "../core/types.hpp"
#include <functional>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace v3 {

struct SettingsCallbacks {
    std::function<void(const Settings&)> on_save;
    std::function<void(const std::string& id, const Rect& r, bool show)> on_live_rect;
    std::function<void()> on_preview_osd;
    std::function<void(float vol, bool muted)> on_preview_osd_custom;
    std::function<void(bool)> on_set_autostart;
    std::function<bool()> on_is_autostart;
    std::function<bool()> on_is_panic;
    std::function<void()> on_toggle_panic;
    std::function<void()> on_reset_defaults;
    std::function<Rect()> on_get_screen_bounds;
    std::function<float()> on_get_dpi_scale;
};

/// Native Win32 Web3-styled tabbed Settings dialog (~1-2 MB while open; 0 MB when closed).
class SettingsWindow {
public:
    void open(HWND owner, Settings* settings, WasapiAudioController* audio, SettingsCallbacks cbs);
    void close();
    bool is_open() const;
    void notify_volume_changed();

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK gallery_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void build_controls(HWND hwnd);
    void switch_tab(int idx);
    void populate_controls();
    void handle_command(WPARAM wp, LPARAM lp);
    void handle_hscroll(HWND slider, LPARAM lp);
    void handle_draw_item(const DRAWITEMSTRUCT* dis);
    LRESULT handle_custom_draw(NMHDR* nm);
    void paint_backdrop(HDC hdc, const RECT& client_rc);
    void apply_edge_to_selected(ScreenEdge edge);
    void update_selected_dimensions(int w, int h, bool save_disk);
    void refresh_mixer_apps();
    void refresh_gallery_cards();
    void scroll_gallery_to(int new_y);

    HWND hwnd_ = nullptr;
    HWND gallery_scroll_hwnd_ = nullptr;
    HFONT font_normal_ = nullptr;
    HFONT font_bold_ = nullptr;
    HFONT font_title_ = nullptr;
    HFONT font_small_ = nullptr;

    HBRUSH br_bg_ = nullptr;
    HBRUSH br_sidebar_ = nullptr;
    HBRUSH br_card_ = nullptr;
    HBRUSH br_input_ = nullptr;

    Settings* settings_ = nullptr;
    WasapiAudioController* audio_ = nullptr;
    SettingsCallbacks cbs_{};

    int current_tab_ = 0;
    int selected_zone_ = 0;
    int gallery_scroll_y_ = 0;
    int gallery_content_h_ = 0;
    int gallery_view_h_ = 0;
    float gallery_preview_vol_ = 0.68f;
    bool gallery_preview_muted_ = false;
    bool populating_ = false;
    std::vector<AppAudioSession> cached_apps_;

    struct TaggedCtrl {
        HWND hwnd;
        int tab; // -1 for always-visible header & left sidebar
        bool in_card = false;
    };
    std::vector<TaggedCtrl> ctrls_;

    struct CardBox {
        int tab;
        int x, y, w, h;
        const wchar_t* title = nullptr;
    };
    std::vector<CardBox> cards_;
};

} // namespace v3
