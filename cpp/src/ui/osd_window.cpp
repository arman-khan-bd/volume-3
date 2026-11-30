#include "osd_window.hpp"

#include <algorithm>
// MSVC Windows SDK <gdiplus.h> relies on min/max macros when NOMINMAX is active.
#if defined(_MSC_VER) && !defined(min)
#define V3_TEMP_GDIPLUS_MINMAX
#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#include <ole2.h>
#include <objidl.h>
#include <gdiplus.h>
#ifdef V3_TEMP_GDIPLUS_MINMAX
#undef min
#undef max
#undef V3_TEMP_GDIPLUS_MINMAX
#endif
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <string>

namespace v3 {

static const wchar_t* kOsdClass = L"V3CppOsdPopup";
static constexpr UINT_PTR kTimerHide = 101;

static std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    return out;
}

static Gdiplus::Color rgb_color(uint32_t rgb, BYTE alpha = 255) {
    return Gdiplus::Color(
        alpha,
        static_cast<BYTE>((rgb >> 16) & 0xFF),
        static_cast<BYTE>((rgb >> 8) & 0xFF),
        static_cast<BYTE>(rgb & 0xFF)
    );
}

static void add_round_rect(Gdiplus::GraphicsPath& path, Gdiplus::RectF r, float rad) {
    if (rad <= 0.5f) {
        path.AddRectangle(r);
        return;
    }
    const float d = std::min(rad * 2.0f, std::min(r.Width, r.Height));
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
}

static void fill_round_rect(
    Gdiplus::Graphics& g,
    Gdiplus::RectF r,
    float rad,
    const Gdiplus::Brush& fill,
    const Gdiplus::Pen* border = nullptr
) {
    Gdiplus::GraphicsPath path;
    add_round_rect(path, r, rad);
    g.FillPath(&fill, &path);
    if (border) {
        g.DrawPath(border, &path);
    }
}

OsdWindow::OsdWindow() {
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&gdiplus_token_, &input, nullptr);
}

OsdWindow::~OsdWindow() {
    if (hwnd_ && IsWindow(hwnd_)) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (gdiplus_token_) {
        Gdiplus::GdiplusShutdown(gdiplus_token_);
        gdiplus_token_ = 0;
    }
}

void OsdWindow::init(HWND /*owner_msg_hwnd*/) {
    if (hwnd_ && IsWindow(hwnd_)) return;
    WNDCLASSW wc{};
    wc.lpfnWndProc = OsdWindow::wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kOsdClass;
    RegisterClassW(&wc);

    const DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
    hwnd_ = CreateWindowExW(
        ex,
        kOsdClass,
        L"Volume 3 OSD",
        WS_POPUP,
        0,
        0,
        320,
        100,
        nullptr,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );
}

LRESULT CALLBACK OsdWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    auto* self = reinterpret_cast<OsdWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_TIMER && wp == kTimerHide && self) {
        KillTimer(hwnd, kTimerHide);
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool OsdWindow::is_foreground_fullscreen() {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == GetDesktopWindow() || fg == GetShellWindow()) return false;

    wchar_t cls[128] = {};
    if (GetClassNameW(fg, cls, 128) > 0) {
        if (wcscmp(cls, L"WorkerW") == 0 ||
            wcscmp(cls, L"Progman") == 0 ||
            wcscmp(cls, L"Shell_TrayWnd") == 0 ||
            wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            wcscmp(cls, L"NotifyIconOverflowWindow") == 0 ||
            wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
            return false;
        }
    }

    const LONG_PTR style = GetWindowLongPtrW(fg, GWL_STYLE);
    if ((style & WS_CHILD) != 0 || (style & WS_CAPTION) == WS_CAPTION) {
        return false;
    }

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) return false;

    RECT rc{};
    if (!GetWindowRect(fg, &rc)) return false;

    const int mon_w = mi.rcMonitor.right - mi.rcMonitor.left;
    const int mon_h = mi.rcMonitor.bottom - mi.rcMonitor.top;
    return (rc.right - rc.left) >= mon_w && (rc.bottom - rc.top) >= mon_h;
}

void OsdWindow::hide_now() {
    if (hwnd_ && IsWindow(hwnd_)) {
        KillTimer(hwnd_, kTimerHide);
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void OsdWindow::show(const OsdDisplayParams& params) {
    if (!params.force_show) {
        if (!params.config.enabled) return;
        if (params.config.hide_in_fullscreen && is_foreground_fullscreen()) return;
    }
    if (!hwnd_ || !IsWindow(hwnd_)) {
        init(nullptr);
    }
    if (!hwnd_) return;

    last_params_ = params;
    render_layered(params);

    KillTimer(hwnd_, kTimerHide);
    const UINT dur = static_cast<UINT>(std::clamp(params.config.duration_ms, 300, 6000));
    SetTimer(hwnd_, kTimerHide, dur, nullptr);
}

void OsdWindow::render_layered(const OsdDisplayParams& p) {
    const float dpi = static_cast<float>(GetDpiForSystem()) / 96.0f;
    const float scale = std::max(1.0f, dpi);

    int base_w = 320;
    int base_h = 96;
    if (p.config.theme == OsdTheme::Volume2Vertical) {
        base_w = 84;
        base_h = 240;
    } else if (p.config.theme == OsdTheme::MinimalPill) {
        base_w = 270;
        base_h = 62;
    } else if (p.config.theme == OsdTheme::Win11Flyout) {
        base_w = 290;
        base_h = 72;
    } else if (p.config.theme == OsdTheme::Win10Metro) {
        base_w = 310;
        base_h = 88;
    }

    const int w = static_cast<int>(std::lround(base_w * scale));
    const int h = static_cast<int>(std::lround(base_h * scale));

    // Resolve monitor & screen position
    POINT cursor{};
    GetCursorPos(&cursor);
    HMONITOR mon = (p.config.position == OsdPosition::NearCursor)
        ? MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST)
        : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);

    const RECT m = mi.rcMonitor;
    const int mw = m.right - m.left;
    const int mh = m.bottom - m.top;
    const int pad = static_cast<int>(28 * scale);
    const int tb_pad = static_cast<int>(64 * scale);

    int px = m.left + (mw - w) / 2;
    int py = m.top + pad;
    switch (p.config.position) {
        case OsdPosition::TopCenter:
            px = m.left + (mw - w) / 2;
            py = m.top + pad;
            break;
        case OsdPosition::TopLeft:
            px = m.left + pad;
            py = m.top + pad;
            break;
        case OsdPosition::TopRight:
            px = m.right - w - pad;
            py = m.top + pad;
            break;
        case OsdPosition::BottomCenter:
            px = m.left + (mw - w) / 2;
            py = m.bottom - h - tb_pad;
            break;
        case OsdPosition::BottomLeft:
            px = m.left + pad;
            py = m.bottom - h - tb_pad;
            break;
        case OsdPosition::BottomRight:
            px = m.right - w - pad;
            py = m.bottom - h - tb_pad;
            break;
        case OsdPosition::Center:
            px = m.left + (mw - w) / 2;
            py = m.top + (mh - h) / 2;
            break;
        case OsdPosition::NearCursor:
            px = std::clamp(static_cast<int>(cursor.x + 18), static_cast<int>(m.left + 8), static_cast<int>(m.right - w - 8));
            py = std::clamp(static_cast<int>(cursor.y - h - 14), static_cast<int>(m.top + 8), static_cast<int>(m.bottom - h - 8));
            break;
    }

    // Create 32-bit ARGB DIB for GDI+ per-pixel alpha
    HDC screen_dc = GetDC(nullptr);
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screen_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

    {
        Gdiplus::Graphics g(mem_dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));

        const int pct = std::clamp(static_cast<int>(std::lround(p.volume * 100.0f)), 0, 100);
        const float eff = p.muted ? 0.0f : (pct / 100.0f);
        const uint32_t acc = (p.config.theme == OsdTheme::NeonCyan)
            ? 0x06B6D4
            : (p.config.theme == OsdTheme::AmberStudio ? 0xF59E0B : p.config.accent_rgb);
        const Gdiplus::Color accent = p.muted ? Gdiplus::Color(255, 239, 68, 68) : rgb_color(acc, 255);

        Gdiplus::Color bg_col(238, 17, 22, 34);
        Gdiplus::Color border_col(95, 255, 255, 255);
        float radius = 14.0f * scale;

        if (p.config.theme == OsdTheme::Win10Metro) {
            bg_col = Gdiplus::Color(246, 20, 20, 22);
            border_col = Gdiplus::Color(110, 90, 90, 96);
            radius = 2.0f;
        } else if (p.config.theme == OsdTheme::GlassBlue) {
            bg_col = Gdiplus::Color(228, 12, 26, 48);
            border_col = rgb_color(acc, 160);
        } else if (p.config.theme == OsdTheme::NeonCyan) {
            bg_col = Gdiplus::Color(242, 8, 14, 24);
            border_col = rgb_color(acc, 220);
        } else if (p.config.theme == OsdTheme::MinimalPill) {
            radius = static_cast<float>(h) * 0.45f;
        }

        const Gdiplus::RectF box(1.5f, 1.5f, static_cast<float>(w) - 3.0f, static_cast<float>(h) - 3.0f);
        Gdiplus::SolidBrush bg_brush(bg_col);
        Gdiplus::Pen border_pen(border_col, 1.5f * scale);
        fill_round_rect(g, box, radius, bg_brush, &border_pen);

        Gdiplus::FontFamily ff(L"Segoe UI");
        Gdiplus::Font title_font(&ff, 11.5f * scale, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font pct_font(&ff, 15.0f * scale, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush text_brush(Gdiplus::Color(255, 241, 245, 249));
        Gdiplus::SolidBrush muted_brush(Gdiplus::Color(255, 148, 163, 184));
        Gdiplus::SolidBrush accent_brush(accent);
        Gdiplus::SolidBrush track_brush(Gdiplus::Color(70, 255, 255, 255));

        wchar_t pct_buf[32] = {};
        if (p.muted) {
            swprintf(pct_buf, 32, L"MUTE");
        } else {
            swprintf(pct_buf, 32, L"%d%%", pct);
        }
        std::wstring target_w = utf8_to_wide(p.target_label.empty() ? "Volume" : p.target_label);

        if (p.config.theme == OsdTheme::Volume2Vertical) {
            // Vertical fader tower
            Gdiplus::StringFormat center_fmt;
            center_fmt.SetAlignment(Gdiplus::StringAlignmentCenter);

            if (p.config.show_percentage) {
                Gdiplus::RectF top_r(4.0f, 12.0f * scale, static_cast<float>(w) - 8.0f, 22.0f * scale);
                g.DrawString(pct_buf, -1, &pct_font, top_r, &center_fmt, &accent_brush);
            }

            const float tr_w = 14.0f * scale;
            const float tr_x = (static_cast<float>(w) - tr_w) / 2.0f;
            const float tr_y = 42.0f * scale;
            const float tr_h = static_cast<float>(h) - 72.0f * scale;
            fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y, tr_w, tr_h), tr_w / 2.0f, track_brush);

            if (eff > 0.005f) {
                const float fill_h = std::max(tr_w, tr_h * eff);
                fill_round_rect(
                    g,
                    Gdiplus::RectF(tr_x, tr_y + (tr_h - fill_h), tr_w, fill_h),
                    tr_w / 2.0f,
                    accent_brush
                );
            }
        } else {
            // Horizontal styles
            const float pad_x = 18.0f * scale;
            const float pad_y = 14.0f * scale;

            Gdiplus::StringFormat right_fmt;
            right_fmt.SetAlignment(Gdiplus::StringAlignmentFar);

            if (p.config.theme == OsdTheme::MinimalPill) {
                const float tr_x = pad_x;
                const float tr_w = static_cast<float>(w) - pad_x * 2.0f - (p.config.show_percentage ? 48.0f * scale : 0.0f);
                const float tr_h = 8.0f * scale;
                const float tr_y = (static_cast<float>(h) - tr_h) / 2.0f;
                fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y, tr_w, tr_h), tr_h / 2.0f, track_brush);
                if (eff > 0.005f) {
                    fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y, std::max(tr_h, tr_w * eff), tr_h), tr_h / 2.0f, accent_brush);
                }
                if (p.config.show_percentage) {
                    Gdiplus::RectF pr(pad_x, (static_cast<float>(h) - 20.0f * scale) / 2.0f, static_cast<float>(w) - pad_x * 2.0f, 22.0f * scale);
                    g.DrawString(pct_buf, -1, &pct_font, pr, &right_fmt, &accent_brush);
                }
            } else {
                // Header row: target label + percentage
                if (p.config.show_target) {
                    Gdiplus::RectF tr_lbl(pad_x, pad_y, static_cast<float>(w) - pad_x * 2.0f - 54.0f * scale, 22.0f * scale);
                    g.DrawString(target_w.c_str(), -1, &title_font, tr_lbl, nullptr, &text_brush);
                }
                if (p.config.show_percentage) {
                    Gdiplus::RectF pr(pad_x, pad_y - 2.0f, static_cast<float>(w) - pad_x * 2.0f, 24.0f * scale);
                    g.DrawString(pct_buf, -1, &pct_font, pr, &right_fmt, &accent_brush);
                }

                // Bar area
                const float bar_y = static_cast<float>(h) - pad_y - 14.0f * scale;
                const float bar_w = static_cast<float>(w) - pad_x * 2.0f;
                const float bar_h = 10.0f * scale;

                if (p.config.theme == OsdTheme::Volume2Classic || p.config.theme == OsdTheme::AmberStudio) {
                    // Segmented LED ticks
                    const int segs = 20;
                    const float gap = 2.5f * scale;
                    const float seg_w = (bar_w - gap * (segs - 1)) / segs;
                    const int on_count = static_cast<int>(std::round(eff * segs));
                    for (int i = 0; i < segs; ++i) {
                        Gdiplus::RectF sr(pad_x + i * (seg_w + gap), bar_y - 2.0f, seg_w, bar_h + 3.0f);
                        g.FillRectangle(i < on_count ? &accent_brush : &track_brush, sr);
                    }
                } else {
                    const float tr_rad = (p.config.theme == OsdTheme::Win10Metro) ? 1.0f : bar_h / 2.0f;
                    fill_round_rect(g, Gdiplus::RectF(pad_x, bar_y, bar_w, bar_h), tr_rad, track_brush);
                    if (eff > 0.005f) {
                        fill_round_rect(g, Gdiplus::RectF(pad_x, bar_y, std::max(bar_h, bar_w * eff), bar_h), tr_rad, accent_brush);
                    }
                }
            }
        }
    }

    POINT src_pt{0, 0};
    SIZE win_sz{w, h};
    POINT dst_pt{px, py};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;

    SetWindowPos(hwnd_, HWND_TOPMOST, px, py, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    UpdateLayeredWindow(hwnd_, screen_dc, &dst_pt, &win_sz, mem_dc, &src_pt, 0, &blend, ULW_ALPHA);

    SelectObject(mem_dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(mem_dc);
    ReleaseDC(nullptr, screen_dc);
}

} // namespace v3
