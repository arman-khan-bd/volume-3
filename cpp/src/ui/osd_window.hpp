#pragma once

#include "../core/types.hpp"
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace v3 {

struct OsdDisplayParams {
    OsdConfig config;
    float volume = 0.5f;
    bool muted = false;
    std::string target_label = "Master Volume";
    bool force_show = false;
};

/// Native GDI+ per-pixel-alpha OSD popup (~0.5 MB RAM, instant display, zero WebView2).
class OsdWindow {
public:
    OsdWindow();
    ~OsdWindow();

    void init(HWND owner_msg_hwnd);
    void show(const OsdDisplayParams& params);
    void hide_now();

    static bool is_foreground_fullscreen();

    /// Renders a scaled live OSD theme preview inside a Web3 Gallery card HDC.
    static void paint_preview_card(
        HDC hdc,
        int width,
        int height,
        const OsdDisplayParams& params,
        bool selected,
        bool hovered
    );

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void render_layered(const OsdDisplayParams& params);

    HWND hwnd_ = nullptr;
    ULONG_PTR gdiplus_token_ = 0;
    OsdDisplayParams last_params_{};
};

} // namespace v3
