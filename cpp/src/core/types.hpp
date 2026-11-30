#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace v3 {

struct Rect {
    int x = 0;
    int y = 0;
    int width = 100;
    int height = 40;

    bool contains(int px, int py) const noexcept {
        return px >= x && px < (x + width) && py >= y && py < (y + height);
    }
};

enum class ScreenEdge {
    Bottom = 0,
    Top = 1,
    Left = 2,
    Right = 3,
};

enum class TargetKind {
    Master = 0,
    Mic = 1,
    App = 2,
    AppUnderCursor = 3,
};

enum class OsdPosition {
    TopCenter = 0,
    TopLeft = 1,
    TopRight = 2,
    BottomCenter = 3,
    BottomLeft = 4,
    BottomRight = 5,
    Center = 6,
    NearCursor = 7,
};

enum class OsdTheme {
    ModernFluent = 0,
    Volume2Classic = 1,
    Volume2Vertical = 2,
    Win11Flyout = 3,
    Win10Metro = 4,
    MinimalPill = 5,
    NeonCyan = 6,
    GlassBlue = 7,
    AmberStudio = 8,
    Web3CyberOrb = 9,
    Web3AuroraGlass = 10,
    MatrixEqualizer = 11,
    MacDynamicIsland = 12,
    CyberpunkHud = 13,
    NothingDotMatrix = 14,
    Web3PlasmaWave = 15,
    CyberRadarRing = 16,
    SynthwaveGrid = 17,
    MinimalFloatingArc = 18,
    HoloPrismBar = 19,
    MatrixRainHud = 20,
    LiquidGlassLight = 21,
    StealthCarbonBar = 22,
    RetroPixelBit = 23,
};

inline constexpr int kOsdThemeCount = 24;

inline const wchar_t* osd_theme_name_w(OsdTheme t) noexcept {
    switch (t) {
        case OsdTheme::ModernFluent: return L"Modern Dark Fluent";
        case OsdTheme::Volume2Classic: return L"Volume2 Classic Bar";
        case OsdTheme::Volume2Vertical: return L"Volume2 Vertical Tower";
        case OsdTheme::Win11Flyout: return L"Windows 11 Flyout";
        case OsdTheme::Win10Metro: return L"Windows 10 Metro";
        case OsdTheme::MinimalPill: return L"Minimal Compact Pill";
        case OsdTheme::NeonCyan: return L"Neon Cyan HUD";
        case OsdTheme::GlassBlue: return L"Glass Blue";
        case OsdTheme::AmberStudio: return L"Amber Studio LED";
        case OsdTheme::Web3CyberOrb: return L"Web3 Cyber Orb";
        case OsdTheme::Web3AuroraGlass: return L"Aurora Mesh Glass";
        case OsdTheme::MatrixEqualizer: return L"Spectrum Equalizer";
        case OsdTheme::MacDynamicIsland: return L"Dynamic Island Pill";
        case OsdTheme::CyberpunkHud: return L"Cyberpunk Terminal";
        case OsdTheme::NothingDotMatrix: return L"Dot Matrix Mono";
        case OsdTheme::Web3PlasmaWave: return L"Plasma Wave HUD";
        case OsdTheme::CyberRadarRing: return L"Cyber Radar Dial";
        case OsdTheme::SynthwaveGrid: return L"Synthwave Sunset";
        case OsdTheme::MinimalFloatingArc: return L"Floating Mini Arc";
        case OsdTheme::HoloPrismBar: return L"Holo Prism Bar";
        case OsdTheme::MatrixRainHud: return L"Matrix Rain HUD";
        case OsdTheme::LiquidGlassLight: return L"Frosted Light Glass";
        case OsdTheme::StealthCarbonBar: return L"Stealth Carbon Blade";
        case OsdTheme::RetroPixelBit: return L"8-Bit Pixel Meter";
    }
    return L"Modern Dark Fluent";
}

struct ScrollZone {
    std::string id = "taskbar-bottom";
    std::string name = "Windows Taskbar";
    ScreenEdge edge = ScreenEdge::Bottom;
    Rect rect{0, 1032, 1920, 48};
    bool enabled = true;
    bool show_highlight = false;

    TargetKind target_kind = TargetKind::Master;
    std::string target_app;

    int step = 2; // 1..15 %
    bool acceleration = false;
    bool invert = false;
    bool middle_click_mute = false;

    float min_volume = 0.0f;
    float max_volume = 1.0f;
    float soft_start_limit = 0.0f; // 0 = disabled, else e.g. 0.08
};

struct OsdConfig {
    bool enabled = true;
    int duration_ms = 1200;
    OsdPosition position = OsdPosition::TopCenter;
    OsdTheme theme = OsdTheme::ModernFluent;
    uint32_t accent_rgb = 0x38BDF8; // 0xRRGGBB
    bool hide_in_fullscreen = true;
    bool show_percentage = true;
    bool show_target = true;
};

struct TimeProfile {
    bool enabled = false;
    int start_hour = 22;
    int end_hour = 7;
    float max_volume = 0.30f;

    bool is_active_at_hour(int hour) const noexcept {
        if (!enabled) return false;
        if (start_hour == end_hour) return true;
        if (start_hour < end_hour) {
            return hour >= start_hour && hour < end_hour;
        }
        return hour >= start_hour || hour < end_hour;
    }
};

struct Settings {
    bool start_at_login = true;
    bool disable_in_fullscreen = true;
    OsdConfig osd;
    TimeProfile night_mode;
    std::vector<ScrollZone> zones;
};

inline float clamp_volume(float v) noexcept {
    return std::clamp(v, 0.0f, 1.0f);
}

inline Rect align_rect_to_edge(
    ScreenEdge edge,
    int desired_w,
    int desired_h,
    const Rect& screen
) noexcept {
    const int sw = std::max(320, screen.width);
    const int sh = std::max(240, screen.height);
    const int w = std::clamp(desired_w, 16, sw);
    const int h = std::clamp(desired_h, 16, sh);

    switch (edge) {
        case ScreenEdge::Bottom:
            return {screen.x + std::max(0, (sw - w) / 2), screen.y + sh - h, w, h};
        case ScreenEdge::Top:
            return {screen.x + std::max(0, (sw - w) / 2), screen.y, w, h};
        case ScreenEdge::Left:
            return {screen.x, screen.y + std::max(0, (sh - h) / 2), w, h};
        case ScreenEdge::Right:
            return {screen.x + sw - w, screen.y + std::max(0, (sh - h) / 2), w, h};
    }
    return {screen.x, screen.y + sh - h, sw, h};
}

inline const ScrollZone* hit_test(const std::vector<ScrollZone>& zones, int px, int py) noexcept {
    for (const auto& z : zones) {
        if (z.enabled && z.rect.contains(px, py)) {
            return &z;
        }
    }
    return nullptr;
}

inline float calculate_step_volume(
    float current_vol,
    int step_pct,
    bool wheel_up,
    bool invert,
    float accel_mult
) noexcept {
    const bool raise = invert ? !wheel_up : wheel_up;
    const float delta = (static_cast<float>(std::clamp(step_pct, 1, 25)) / 100.0f) * accel_mult;
    return clamp_volume(raise ? (current_vol + delta) : (current_vol - delta));
}

inline float apply_volume_limits(
    float target_vol,
    float current_vol,
    float min_vol,
    float max_vol,
    float soft_start_limit,
    float night_cap
) noexcept {
    float v = clamp_volume(target_vol);
    if (soft_start_limit > 0.001f) {
        const float diff = v - current_vol;
        if (diff > soft_start_limit) v = current_vol + soft_start_limit;
        else if (diff < -soft_start_limit) v = current_vol - soft_start_limit;
    }
    const float lo = clamp_volume(min_vol);
    float hi = clamp_volume(max_vol);
    if (night_cap > 0.0f && night_cap < hi) {
        hi = night_cap;
    }
    if (lo > hi) return hi;
    return std::clamp(v, lo, hi);
}

inline float calculate_accel_multiplier(uint64_t delta_ms, bool enabled) noexcept {
    if (!enabled) return 1.0f;
    if (delta_ms <= 28) return 2.5f;
    if (delta_ms <= 65) return 1.75f;
    return 1.0f;
}

inline std::string edge_to_string(ScreenEdge e) {
    switch (e) {
        case ScreenEdge::Bottom: return "bottom";
        case ScreenEdge::Top: return "top";
        case ScreenEdge::Left: return "left";
        case ScreenEdge::Right: return "right";
    }
    return "bottom";
}

inline ScreenEdge edge_from_string(const std::string& s) {
    if (s == "top") return ScreenEdge::Top;
    if (s == "left") return ScreenEdge::Left;
    if (s == "right") return ScreenEdge::Right;
    return ScreenEdge::Bottom;
}

inline std::string target_kind_to_string(TargetKind k) {
    switch (k) {
        case TargetKind::Master: return "master";
        case TargetKind::Mic: return "mic";
        case TargetKind::App: return "app";
        case TargetKind::AppUnderCursor: return "app_under_cursor";
    }
    return "master";
}

inline TargetKind target_kind_from_string(const std::string& s) {
    if (s == "mic") return TargetKind::Mic;
    if (s == "app") return TargetKind::App;
    if (s == "app_under_cursor") return TargetKind::AppUnderCursor;
    return TargetKind::Master;
}

} // namespace v3
