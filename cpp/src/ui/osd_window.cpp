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

static uint32_t effective_accent_rgb(const OsdDisplayParams& p) {
    if (p.muted) return 0xEF4444;
    if (p.config.theme == OsdTheme::NeonCyan) return 0x06B6D4;
    if (p.config.theme == OsdTheme::AmberStudio) return 0xF59E0B;
    if (p.config.theme == OsdTheme::CyberpunkHud) return 0xF43F5E;
    if (p.config.theme == OsdTheme::NothingDotMatrix) return 0xE11D48;
    if (p.config.theme == OsdTheme::CyberRadarRing) return 0x22D3EE;
    if (p.config.theme == OsdTheme::SynthwaveGrid) return 0xEC4899;
    if (p.config.theme == OsdTheme::MatrixRainHud) return 0x22C55E;
    if (p.config.theme == OsdTheme::RetroPixelBit) return 0xFACC15;
    return p.config.accent_rgb;
}

static void theme_base_size(OsdTheme t, int& out_w, int& out_h) {
    out_w = 320;
    out_h = 96;
    switch (t) {
        case OsdTheme::Volume2Vertical:
            out_w = 84;
            out_h = 240;
            break;
        case OsdTheme::MinimalPill:
        case OsdTheme::StealthCarbonBar:
            out_w = 276;
            out_h = 60;
            break;
        case OsdTheme::Win11Flyout:
            out_w = 296;
            out_h = 72;
            break;
        case OsdTheme::Win10Metro:
            out_w = 310;
            out_h = 88;
            break;
        case OsdTheme::Web3CyberOrb:
        case OsdTheme::CyberRadarRing:
            out_w = 148;
            out_h = 148;
            break;
        case OsdTheme::Web3AuroraGlass:
        case OsdTheme::Web3PlasmaWave:
        case OsdTheme::HoloPrismBar:
            out_w = 332;
            out_h = 98;
            break;
        case OsdTheme::MatrixEqualizer:
            out_w = 328;
            out_h = 102;
            break;
        case OsdTheme::MacDynamicIsland:
            out_w = 280;
            out_h = 56;
            break;
        case OsdTheme::CyberpunkHud:
        case OsdTheme::SynthwaveGrid:
        case OsdTheme::MatrixRainHud:
            out_w = 334;
            out_h = 96;
            break;
        case OsdTheme::MinimalFloatingArc:
            out_w = 220;
            out_h = 128;
            break;
        case OsdTheme::NothingDotMatrix:
        case OsdTheme::LiquidGlassLight:
        case OsdTheme::RetroPixelBit:
            out_w = 320;
            out_h = 88;
            break;
        default:
            break;
    }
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

static void add_chamfer_rect(Gdiplus::GraphicsPath& path, Gdiplus::RectF r, float cut) {
    const Gdiplus::PointF pts[8] = {
        {r.X + cut, r.Y},
        {r.X + r.Width - cut, r.Y},
        {r.X + r.Width, r.Y + cut},
        {r.X + r.Width, r.Y + r.Height - cut},
        {r.X + r.Width - cut, r.Y + r.Height},
        {r.X + cut, r.Y + r.Height},
        {r.X, r.Y + r.Height - cut},
        {r.X, r.Y + cut},
    };
    path.AddPolygon(pts, 8);
}

static void paint_osd_artwork(
    Gdiplus::Graphics& g,
    float ox,
    float oy,
    float w,
    float h,
    float scale,
    const OsdDisplayParams& p
) {
    const int pct = std::clamp(static_cast<int>(std::lround(p.volume * 100.0f)), 0, 100);
    const float eff = p.muted ? 0.0f : (pct / 100.0f);
    const uint32_t acc = effective_accent_rgb(p);
    const Gdiplus::Color accent = rgb_color(acc, 255);
    const Gdiplus::Color accent_soft = rgb_color(acc, 95);
    const Gdiplus::Color secondary = p.muted ? Gdiplus::Color(255, 248, 113, 113) : Gdiplus::Color(255, 139, 92, 246);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font title_font(&ff, std::max(7.0f, 11.5f * scale), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font small_font(&ff, std::max(6.5f, 9.5f * scale), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font pct_font(&ff, std::max(8.0f, 15.0f * scale), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font big_pct_font(&ff, std::max(10.0f, 22.0f * scale), Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

    Gdiplus::SolidBrush text_brush(Gdiplus::Color(255, 241, 245, 249));
    Gdiplus::SolidBrush muted_brush(Gdiplus::Color(255, 148, 163, 184));
    Gdiplus::SolidBrush accent_brush(accent);
    Gdiplus::SolidBrush track_brush(Gdiplus::Color(68, 255, 255, 255));

    wchar_t pct_buf[32] = {};
    if (p.muted) {
        swprintf(pct_buf, 32, L"MUTE");
    } else {
        swprintf(pct_buf, 32, L"%d%%", pct);
    }
    const std::wstring target_w = utf8_to_wide(p.target_label.empty() ? "Volume" : p.target_label);
    const Gdiplus::RectF box(ox + 1.5f * scale, oy + 1.5f * scale, w - 3.0f * scale, h - 3.0f * scale);

    // 1) Circular Orb & Radar Dial (radial HUDs)
    if (p.config.theme == OsdTheme::Web3CyberOrb || p.config.theme == OsdTheme::CyberRadarRing) {
        const bool radar = (p.config.theme == OsdTheme::CyberRadarRing);
        const float cx = ox + w * 0.5f;
        const float cy = oy + h * 0.5f;
        const float rad = std::min(w, h) * 0.45f;
        Gdiplus::RectF circle(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);

        Gdiplus::LinearGradientBrush orb_bg(
            circle,
            radar ? Gdiplus::Color(248, 6, 18, 24) : Gdiplus::Color(246, 13, 18, 34),
            radar ? Gdiplus::Color(248, 8, 32, 36) : Gdiplus::Color(246, 22, 16, 46),
            Gdiplus::LinearGradientModeForwardDiagonal
        );
        g.FillEllipse(&orb_bg, circle);
        Gdiplus::Pen outer_ring(radar ? rgb_color(acc, 180) : Gdiplus::Color(110, 56, 189, 248), 1.5f * scale);
        g.DrawEllipse(&outer_ring, circle);

        if (radar) {
            Gdiplus::Pen tick_pen(Gdiplus::Color(80, 34, 211, 238), 1.2f * scale);
            for (int k = 0; k < 12; ++k) {
                const float ang = static_cast<float>(k) * (3.14159265f / 6.0f);
                const float r1 = rad * 0.86f;
                const float r2 = rad * 0.94f;
                g.DrawLine(&tick_pen, cx + std::cos(ang) * r1, cy + std::sin(ang) * r1, cx + std::cos(ang) * r2, cy + std::sin(ang) * r2);
            }
        }

        const float arc_pad = 12.0f * scale;
        Gdiplus::RectF arc_rc(circle.X + arc_pad, circle.Y + arc_pad, circle.Width - arc_pad * 2.0f, circle.Height - arc_pad * 2.0f);
        const float stroke = std::max(3.5f, (radar ? 6.5f : 8.5f) * scale);
        Gdiplus::Pen arc_track(Gdiplus::Color(70, 148, 163, 184), stroke);
        arc_track.SetStartCap(Gdiplus::LineCapRound);
        arc_track.SetEndCap(Gdiplus::LineCapRound);
        g.DrawArc(&arc_track, arc_rc, radar ? -90.0f : 135.0f, radar ? 360.0f : 270.0f);

        if (eff > 0.005f) {
            Gdiplus::LinearGradientBrush arc_grad(
                arc_rc,
                accent,
                radar ? Gdiplus::Color(255, 16, 185, 129) : secondary,
                Gdiplus::LinearGradientModeHorizontal
            );
            Gdiplus::Pen arc_fill(&arc_grad, stroke);
            arc_fill.SetStartCap(Gdiplus::LineCapRound);
            arc_fill.SetEndCap(Gdiplus::LineCapRound);
            g.DrawArc(&arc_fill, arc_rc, radar ? -90.0f : 135.0f, (radar ? 360.0f : 270.0f) * eff);
        }

        Gdiplus::StringFormat center_fmt;
        center_fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
        center_fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        if (p.config.show_percentage) {
            Gdiplus::RectF pr(ox, cy - 16.0f * scale, w, 26.0f * scale);
            g.DrawString(pct_buf, -1, &big_pct_font, pr, &center_fmt, &text_brush);
        }
        if (p.config.show_target) {
            Gdiplus::RectF tr(ox + 16.0f * scale, cy + 16.0f * scale, w - 32.0f * scale, 18.0f * scale);
            g.DrawString(target_w.c_str(), -1, &small_font, tr, &center_fmt, &accent_brush);
        }
        return;
    }

    // 1b) Floating Semi-Circle Mini Arc Gauge
    if (p.config.theme == OsdTheme::MinimalFloatingArc) {
        Gdiplus::SolidBrush arc_bg(Gdiplus::Color(242, 12, 16, 28));
        Gdiplus::Pen arc_bdr(Gdiplus::Color(100, 129, 140, 248), 1.3f * scale);
        fill_round_rect(g, box, 18.0f * scale, arc_bg, &arc_bdr);

        const float aw = std::min(w - 40.0f * scale, (h - 28.0f * scale) * 1.55f);
        const float ax = ox + (w - aw) * 0.5f;
        const float ay = oy + 14.0f * scale;
        Gdiplus::RectF arc_rc(ax, ay, aw, aw);
        const float st = std::max(4.0f, 8.5f * scale);
        Gdiplus::Pen tr_p(Gdiplus::Color(70, 255, 255, 255), st);
        tr_p.SetStartCap(Gdiplus::LineCapRound);
        tr_p.SetEndCap(Gdiplus::LineCapRound);
        g.DrawArc(&tr_p, arc_rc, 180.0f, 180.0f);
        if (eff > 0.005f) {
            Gdiplus::Pen fg_p(accent, st);
            fg_p.SetStartCap(Gdiplus::LineCapRound);
            fg_p.SetEndCap(Gdiplus::LineCapRound);
            g.DrawArc(&fg_p, arc_rc, 180.0f, 180.0f * eff);
        }
        Gdiplus::StringFormat cf;
        cf.SetAlignment(Gdiplus::StringAlignmentCenter);
        if (p.config.show_percentage) {
            g.DrawString(pct_buf, -1, &big_pct_font, Gdiplus::RectF(ox, oy + h * 0.44f, w, 28.0f * scale), &cf, &text_brush);
        }
        if (p.config.show_target) {
            g.DrawString(target_w.c_str(), -1, &small_font, Gdiplus::RectF(ox + 12.0f * scale, oy + h - 24.0f * scale, w - 24.0f * scale, 18.0f * scale), &cf, &muted_brush);
        }
        return;
    }

    // 2) Vertical Fader Tower
    if (p.config.theme == OsdTheme::Volume2Vertical) {
        Gdiplus::SolidBrush bg_brush(Gdiplus::Color(240, 14, 19, 32));
        Gdiplus::Pen border_pen(Gdiplus::Color(110, 255, 255, 255), 1.4f * scale);
        fill_round_rect(g, box, 14.0f * scale, bg_brush, &border_pen);

        Gdiplus::StringFormat center_fmt;
        center_fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
        if (p.config.show_percentage) {
            Gdiplus::RectF top_r(ox + 4.0f * scale, oy + 12.0f * scale, w - 8.0f * scale, 22.0f * scale);
            g.DrawString(pct_buf, -1, &pct_font, top_r, &center_fmt, &accent_brush);
        }
        const float tr_w = 14.0f * scale;
        const float tr_x = ox + (w - tr_w) / 2.0f;
        const float tr_y = oy + 42.0f * scale;
        const float tr_h = h - 72.0f * scale;
        fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y, tr_w, tr_h), tr_w / 2.0f, track_brush);
        if (eff > 0.005f) {
            const float fill_h = std::max(tr_w, tr_h * eff);
            fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y + (tr_h - fill_h), tr_w, fill_h), tr_w / 2.0f, accent_brush);
        }
        return;
    }

    // 3) Horizontal themes: background card styling
    const bool is_light_glass = (p.config.theme == OsdTheme::LiquidGlassLight);
    if (p.config.theme == OsdTheme::Web3AuroraGlass || p.config.theme == OsdTheme::HoloPrismBar) {
        Gdiplus::LinearGradientBrush aurora_bg(
            box,
            p.config.theme == OsdTheme::HoloPrismBar ? Gdiplus::Color(244, 15, 24, 44) : Gdiplus::Color(242, 13, 20, 40),
            p.config.theme == OsdTheme::HoloPrismBar ? Gdiplus::Color(244, 24, 34, 62) : Gdiplus::Color(242, 30, 17, 54),
            Gdiplus::LinearGradientModeHorizontal
        );
        Gdiplus::LinearGradientBrush aurora_border_brush(box, accent, secondary, Gdiplus::LinearGradientModeHorizontal);
        Gdiplus::Pen aurora_pen(&aurora_border_brush, 1.6f * scale);
        fill_round_rect(g, box, 16.0f * scale, aurora_bg, &aurora_pen);
    } else if (p.config.theme == OsdTheme::Web3PlasmaWave || p.config.theme == OsdTheme::SynthwaveGrid) {
        Gdiplus::LinearGradientBrush sw_bg(
            box,
            p.config.theme == OsdTheme::SynthwaveGrid ? Gdiplus::Color(246, 28, 12, 46) : Gdiplus::Color(244, 10, 18, 36),
            p.config.theme == OsdTheme::SynthwaveGrid ? Gdiplus::Color(246, 52, 16, 48) : Gdiplus::Color(244, 16, 28, 56),
            Gdiplus::LinearGradientModeForwardDiagonal
        );
        Gdiplus::Pen sw_pen(accent, 1.5f * scale);
        fill_round_rect(g, box, 14.0f * scale, sw_bg, &sw_pen);
    } else if (p.config.theme == OsdTheme::CyberpunkHud || p.config.theme == OsdTheme::StealthCarbonBar) {
        const float cut = (p.config.theme == OsdTheme::StealthCarbonBar ? 9.0f : 12.0f) * scale;
        Gdiplus::GraphicsPath cp;
        add_chamfer_rect(cp, box, cut);
        Gdiplus::SolidBrush cp_bg(p.config.theme == OsdTheme::StealthCarbonBar ? Gdiplus::Color(248, 14, 16, 22) : Gdiplus::Color(246, 10, 12, 20));
        Gdiplus::Pen cp_pen(accent, 1.6f * scale);
        g.FillPath(&cp_bg, &cp);
        g.DrawPath(&cp_pen, &cp);
        Gdiplus::SolidBrush corner_br(accent);
        g.FillRectangle(&corner_br, box.X + cut + 4.0f * scale, box.Y + 4.0f * scale, 36.0f * scale, 2.5f * scale);
    } else if (p.config.theme == OsdTheme::MatrixRainHud) {
        Gdiplus::SolidBrush m_bg(Gdiplus::Color(246, 6, 18, 10));
        Gdiplus::Pen m_pen(Gdiplus::Color(210, 34, 197, 94), 1.4f * scale);
        fill_round_rect(g, box, 8.0f * scale, m_bg, &m_pen);
    } else if (p.config.theme == OsdTheme::RetroPixelBit) {
        Gdiplus::SolidBrush r_bg(Gdiplus::Color(248, 18, 18, 28));
        Gdiplus::Pen r_pen(accent, 2.0f * scale);
        g.FillRectangle(&r_bg, box);
        g.DrawRectangle(&r_pen, box);
    } else if (is_light_glass) {
        Gdiplus::LinearGradientBrush l_bg(
            box,
            Gdiplus::Color(238, 241, 245, 252),
            Gdiplus::Color(238, 224, 232, 246),
            Gdiplus::LinearGradientModeVertical
        );
        Gdiplus::Pen l_pen(Gdiplus::Color(200, 255, 255, 255), 1.5f * scale);
        fill_round_rect(g, box, 16.0f * scale, l_bg, &l_pen);
    } else if (p.config.theme == OsdTheme::MacDynamicIsland) {
        Gdiplus::SolidBrush di_bg(Gdiplus::Color(248, 6, 8, 12));
        Gdiplus::Pen di_pen(Gdiplus::Color(80, 255, 255, 255), 1.0f * scale);
        fill_round_rect(g, box, box.Height * 0.48f, di_bg, &di_pen);
    } else if (p.config.theme == OsdTheme::NothingDotMatrix) {
        Gdiplus::SolidBrush n_bg(Gdiplus::Color(246, 12, 12, 14));
        Gdiplus::Pen n_pen(Gdiplus::Color(90, 255, 255, 255), 1.2f * scale);
        fill_round_rect(g, box, 18.0f * scale, n_bg, &n_pen);
    } else {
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
            radius = h * 0.45f;
        }
        Gdiplus::SolidBrush bg_brush(bg_col);
        Gdiplus::Pen border_pen(border_col, 1.4f * scale);
        fill_round_rect(g, box, radius, bg_brush, &border_pen);
    }

    // 4) Interior layout by horizontal theme variant
    const float pad_x = 18.0f * scale;
    const float pad_y = 14.0f * scale;
    Gdiplus::StringFormat right_fmt;
    right_fmt.SetAlignment(Gdiplus::StringAlignmentFar);

    if (p.config.theme == OsdTheme::MinimalPill || p.config.theme == OsdTheme::MacDynamicIsland ||
        p.config.theme == OsdTheme::StealthCarbonBar) {
        const bool is_island = (p.config.theme == OsdTheme::MacDynamicIsland);
        const bool is_stealth = (p.config.theme == OsdTheme::StealthCarbonBar);
        const float badge_w = ((is_island || is_stealth) && p.config.show_target) ? 60.0f * scale : 0.0f;
        if (badge_w > 0.0f) {
            Gdiplus::RectF br(ox + pad_x, oy + (h - 18.0f * scale) * 0.5f, badge_w, 20.0f * scale);
            g.DrawString(is_stealth ? L"VOL" : L"AUDIO", -1, &small_font, br, nullptr, is_stealth ? &accent_brush : &muted_brush);
        }
        const float tr_x = ox + pad_x + badge_w;
        const float tr_w = w - pad_x * 2.0f - badge_w - (p.config.show_percentage ? 50.0f * scale : 0.0f);
        const float tr_h = (is_stealth ? 5.0f : 8.0f) * scale;
        const float tr_y = oy + (h - tr_h) / 2.0f;
        fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y, tr_w, tr_h), tr_h / 2.0f, track_brush);
        if (eff > 0.005f) {
            fill_round_rect(g, Gdiplus::RectF(tr_x, tr_y, std::max(tr_h, tr_w * eff), tr_h), tr_h / 2.0f, accent_brush);
        }
        if (p.config.show_percentage) {
            Gdiplus::RectF pr(ox + pad_x, oy + (h - 20.0f * scale) / 2.0f, w - pad_x * 2.0f, 22.0f * scale);
            g.DrawString(pct_buf, -1, &pct_font, pr, &right_fmt, &accent_brush);
        }
        return;
    }

    Gdiplus::SolidBrush dark_txt(Gdiplus::Color(255, 15, 23, 42));
    Gdiplus::SolidBrush light_track(Gdiplus::Color(55, 15, 23, 42));
    Gdiplus::Brush& active_txt = is_light_glass ? static_cast<Gdiplus::Brush&>(dark_txt) : text_brush;
    Gdiplus::Brush& active_track = is_light_glass ? static_cast<Gdiplus::Brush&>(light_track) : track_brush;

    // Header row: target label + percentage
    if (p.config.show_target) {
        Gdiplus::RectF tr_lbl(ox + pad_x, oy + pad_y, w - pad_x * 2.0f - 54.0f * scale, 22.0f * scale);
        g.DrawString(target_w.c_str(), -1, &title_font, tr_lbl, nullptr, &active_txt);
    }
    if (p.config.show_percentage) {
        Gdiplus::RectF pr(ox + pad_x, oy + pad_y - 2.0f * scale, w - pad_x * 2.0f, 24.0f * scale);
        g.DrawString(pct_buf, -1, &pct_font, pr, &right_fmt, &accent_brush);
    }

    const float bar_y = oy + h - pad_y - 16.0f * scale;
    const float bar_w = w - pad_x * 2.0f;
    const float bar_h = 10.0f * scale;

    if (p.config.theme == OsdTheme::MatrixEqualizer || p.config.theme == OsdTheme::Web3PlasmaWave) {
        const bool wave = (p.config.theme == OsdTheme::Web3PlasmaWave);
        const int cols = wave ? 18 : 14;
        const float gap = (wave ? 3.0f : 4.0f) * scale;
        const float cw = (bar_w - gap * (cols - 1)) / cols;
        const float max_bh = 34.0f * scale;
        const float base_bottom = oy + h - pad_y;
        const int active_cols = static_cast<int>(std::round(eff * cols));
        for (int i = 0; i < cols; ++i) {
            const float norm_h = wave
                ? (0.35f + 0.65f * std::abs(std::sin(static_cast<float>(i) * 0.55f + 0.6f)))
                : (0.28f + 0.72f * (static_cast<float>(i + 1) / cols));
            const float ch = max_bh * norm_h;
            const Gdiplus::RectF col_rc(ox + pad_x + i * (cw + gap), base_bottom - ch, cw, ch);
            if (i < active_cols) {
                Gdiplus::LinearGradientBrush eq_br(col_rc, secondary, accent, Gdiplus::LinearGradientModeVertical);
                fill_round_rect(g, col_rc, cw * 0.35f, eq_br);
            } else {
                fill_round_rect(g, col_rc, cw * 0.35f, active_track);
            }
        }
    } else if (p.config.theme == OsdTheme::NothingDotMatrix) {
        const int cols = 20;
        const int rows = 3;
        const float gap_x = (bar_w - cols * (7.0f * scale)) / std::max(1, cols - 1);
        const float dot_sz = std::max(2.5f, 6.5f * scale);
        const float top_y = bar_y - 10.0f * scale;
        const int on_cols = static_cast<int>(std::round(eff * cols));
        Gdiplus::SolidBrush white_dot(Gdiplus::Color(235, 248, 250, 252));
        for (int c = 0; c < cols; ++c) {
            for (int r = 0; r < rows; ++r) {
                const float dx = ox + pad_x + c * (dot_sz + std::max(1.5f, gap_x));
                const float dy = top_y + r * (dot_sz + 3.0f * scale);
                const bool lit = (c < on_cols);
                Gdiplus::Brush* br = lit ? (c == on_cols - 1 ? static_cast<Gdiplus::Brush*>(&accent_brush) : &white_dot)
                                         : static_cast<Gdiplus::Brush*>(&active_track);
                g.FillEllipse(br, dx, dy, dot_sz, dot_sz);
            }
        }
    } else if (p.config.theme == OsdTheme::Volume2Classic || p.config.theme == OsdTheme::AmberStudio ||
               p.config.theme == OsdTheme::CyberpunkHud || p.config.theme == OsdTheme::MatrixRainHud ||
               p.config.theme == OsdTheme::RetroPixelBit) {
        const int segs = (p.config.theme == OsdTheme::RetroPixelBit) ? 16 : 20;
        const float gap = (p.config.theme == OsdTheme::RetroPixelBit ? 3.5f : 2.5f) * scale;
        const float seg_w = (bar_w - gap * (segs - 1)) / segs;
        const int on_count = static_cast<int>(std::round(eff * segs));
        for (int i = 0; i < segs; ++i) {
            Gdiplus::RectF sr(ox + pad_x + i * (seg_w + gap), bar_y - 2.0f * scale, seg_w, bar_h + 3.0f * scale);
            g.FillRectangle(i < on_count ? &accent_brush : &active_track, sr);
        }
    } else if (p.config.theme == OsdTheme::Web3AuroraGlass || p.config.theme == OsdTheme::SynthwaveGrid ||
               p.config.theme == OsdTheme::HoloPrismBar) {
        const float rad = bar_h / 2.0f;
        fill_round_rect(g, Gdiplus::RectF(ox + pad_x, bar_y, bar_w, bar_h), rad, active_track);
        if (eff > 0.005f) {
            const float fw = std::max(bar_h, bar_w * eff);
            Gdiplus::RectF fg_rc(ox + pad_x, bar_y, fw, bar_h);
            Gdiplus::SolidBrush halo(accent_soft);
            fill_round_rect(g, Gdiplus::RectF(fg_rc.X - 2.0f * scale, fg_rc.Y - 2.0f * scale, fw + 4.0f * scale, bar_h + 4.0f * scale), rad, halo);
            const Gdiplus::Color g2 = (p.config.theme == OsdTheme::SynthwaveGrid)
                ? Gdiplus::Color(255, 245, 158, 11)
                : (p.config.theme == OsdTheme::HoloPrismBar ? Gdiplus::Color(255, 16, 185, 129) : secondary);
            Gdiplus::LinearGradientBrush grad_fill(fg_rc, accent, g2, Gdiplus::LinearGradientModeHorizontal);
            fill_round_rect(g, fg_rc, rad, grad_fill);
        }
    } else {
        const float tr_rad = (p.config.theme == OsdTheme::Win10Metro) ? 1.0f : bar_h / 2.0f;
        fill_round_rect(g, Gdiplus::RectF(ox + pad_x, bar_y, bar_w, bar_h), tr_rad, active_track);
        if (eff > 0.005f) {
            fill_round_rect(g, Gdiplus::RectF(ox + pad_x, bar_y, std::max(bar_h, bar_w * eff), bar_h), tr_rad, accent_brush);
        }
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
    theme_base_size(p.config.theme, base_w, base_h);

    const int w = static_cast<int>(std::lround(base_w * scale));
    const int h = static_cast<int>(std::lround(base_h * scale));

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
        paint_osd_artwork(g, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), scale, p);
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

void OsdWindow::paint_preview_card(
    HDC hdc,
    int width,
    int height,
    const OsdDisplayParams& params,
    bool selected,
    bool hovered
) {
    if (width <= 8 || height <= 8) return;

    HDC mem_dc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, width, height);
    HGDIOBJ old = SelectObject(mem_dc, bmp);

    {
        Gdiplus::Graphics g(mem_dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

        g.Clear(Gdiplus::Color(255, 11, 15, 25));

        const Gdiplus::RectF card_rc(2.0f, 2.0f, static_cast<float>(width) - 4.0f, static_cast<float>(height) - 4.0f);
        Gdiplus::LinearGradientBrush card_bg(
            card_rc,
            selected ? Gdiplus::Color(255, 20, 30, 54) : Gdiplus::Color(255, 16, 23, 38),
            selected ? Gdiplus::Color(255, 26, 22, 52) : Gdiplus::Color(255, 13, 18, 30),
            Gdiplus::LinearGradientModeForwardDiagonal
        );
        const Gdiplus::Color border_col = selected
            ? Gdiplus::Color(255, 56, 189, 248)
            : (hovered ? Gdiplus::Color(200, 99, 102, 241) : Gdiplus::Color(255, 34, 48, 74));
        Gdiplus::Pen border_pen(border_col, selected ? 2.0f : 1.1f);
        fill_round_rect(g, card_rc, 12.0f, card_bg, &border_pen);

        // Fit the actual OSD artwork cleanly inside the top 72% of the card
        int bw = 320;
        int bh = 96;
        theme_base_size(params.config.theme, bw, bh);

        const float avail_w = static_cast<float>(width) - 24.0f;
        const float avail_h = static_cast<float>(height) - 42.0f;
        const float fit = std::min(avail_w / static_cast<float>(bw), avail_h / static_cast<float>(bh));
        const float rw = bw * fit;
        const float rh = bh * fit;
        const float rx = (static_cast<float>(width) - rw) * 0.5f;
        const float ry = 10.0f + (avail_h - rh) * 0.5f;

        paint_osd_artwork(g, rx, ry, rw, rh, fit, params);

        // Footer caption + ACTIVE pill
        const float footer_y = static_cast<float>(height) - 24.0f;
        Gdiplus::FontFamily ff(L"Segoe UI");
        Gdiplus::Font lbl_font(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font badge_font(&ff, 9.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush lbl_br(selected ? Gdiplus::Color(255, 224, 242, 254) : Gdiplus::Color(255, 203, 213, 225));
        const wchar_t* tname = osd_theme_name_w(params.config.theme);
        g.DrawString(
            tname,
            -1,
            &lbl_font,
            Gdiplus::RectF(12.0f, footer_y, static_cast<float>(width) - (selected ? 74.0f : 22.0f), 20.0f),
            nullptr,
            &lbl_br
        );

        if (selected) {
            const Gdiplus::RectF pill(static_cast<float>(width) - 62.0f, footer_y + 1.0f, 50.0f, 16.0f);
            Gdiplus::SolidBrush pill_bg(Gdiplus::Color(255, 14, 165, 233));
            fill_round_rect(g, pill, 8.0f, pill_bg);
            Gdiplus::StringFormat cf;
            cf.SetAlignment(Gdiplus::StringAlignmentCenter);
            cf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            Gdiplus::SolidBrush pill_txt(Gdiplus::Color(255, 8, 12, 20));
            g.DrawString(L"ACTIVE", -1, &badge_font, pill, &cf, &pill_txt);
        }
    }

    BitBlt(hdc, 0, 0, width, height, mem_dc, 0, 0, SRCCOPY);
    SelectObject(mem_dc, old);
    DeleteObject(bmp);
    DeleteDC(mem_dc);
}

} // namespace v3
