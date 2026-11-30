#include "config.hpp"

#include <cstdlib>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace v3 {

static std::string trim_copy(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) {
        s.pop_back();
    }
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) {
        ++i;
    }
    return s.substr(i);
}

static int parse_int_safe(const std::string& s, int fallback) {
    try {
        return std::stoi(s);
    } catch (...) {
        return fallback;
    }
}

static float parse_float_safe(const std::string& s, float fallback) {
    try {
        return std::stof(s);
    } catch (...) {
        return fallback;
    }
}

static bool parse_bool_safe(const std::string& s, bool fallback) {
    if (s == "1" || s == "true" || s == "True") return true;
    if (s == "0" || s == "false" || s == "False") return false;
    return fallback;
}

Settings ConfigStore::default_settings(const Rect& screen, float dpi_scale) {
    Settings s;
    const float sc = std::max(1.0f, dpi_scale);
    const int taskbar_h = static_cast<int>(std::lround(48.0f * sc));

    ScrollZone z;
    z.id = "zone-1";
    z.name = "Windows Taskbar";
    z.edge = ScreenEdge::Bottom;
    z.rect = align_rect_to_edge(ScreenEdge::Bottom, screen.width, taskbar_h, screen);
    z.enabled = true;
    z.show_highlight = false;
    z.target_kind = TargetKind::Master;
    z.step = 2;
    s.zones.push_back(z);
    return s;
}

std::string ConfigStore::serialize(const Settings& s) {
    std::ostringstream out;
    out << "[general]\n";
    out << "start_at_login=" << (s.start_at_login ? 1 : 0) << "\n";
    out << "disable_in_fullscreen=" << (s.disable_in_fullscreen ? 1 : 0) << "\n\n";

    out << "[osd]\n";
    out << "enabled=" << (s.osd.enabled ? 1 : 0) << "\n";
    out << "duration_ms=" << s.osd.duration_ms << "\n";
    out << "position=" << static_cast<int>(s.osd.position) << "\n";
    out << "theme=" << static_cast<int>(s.osd.theme) << "\n";
    out << "accent_rgb=" << s.osd.accent_rgb << "\n";
    out << "hide_in_fullscreen=" << (s.osd.hide_in_fullscreen ? 1 : 0) << "\n";
    out << "show_percentage=" << (s.osd.show_percentage ? 1 : 0) << "\n";
    out << "show_target=" << (s.osd.show_target ? 1 : 0) << "\n\n";

    out << "[night]\n";
    out << "enabled=" << (s.night_mode.enabled ? 1 : 0) << "\n";
    out << "start_hour=" << s.night_mode.start_hour << "\n";
    out << "end_hour=" << s.night_mode.end_hour << "\n";
    out << "max_volume=" << s.night_mode.max_volume << "\n\n";

    out << "[zones]\n";
    out << "count=" << s.zones.size() << "\n\n";

    for (size_t i = 0; i < s.zones.size(); ++i) {
        const auto& z = s.zones[i];
        out << "[zone." << i << "]\n";
        out << "id=" << z.id << "\n";
        out << "name=" << z.name << "\n";
        out << "edge=" << edge_to_string(z.edge) << "\n";
        out << "x=" << z.rect.x << "\n";
        out << "y=" << z.rect.y << "\n";
        out << "w=" << z.rect.width << "\n";
        out << "h=" << z.rect.height << "\n";
        out << "enabled=" << (z.enabled ? 1 : 0) << "\n";
        out << "show_highlight=" << (z.show_highlight ? 1 : 0) << "\n";
        out << "target_kind=" << target_kind_to_string(z.target_kind) << "\n";
        out << "target_app=" << z.target_app << "\n";
        out << "step=" << z.step << "\n";
        out << "acceleration=" << (z.acceleration ? 1 : 0) << "\n";
        out << "invert=" << (z.invert ? 1 : 0) << "\n";
        out << "middle_click_mute=" << (z.middle_click_mute ? 1 : 0) << "\n";
        out << "min_volume=" << z.min_volume << "\n";
        out << "max_volume=" << z.max_volume << "\n";
        out << "soft_start_limit=" << z.soft_start_limit << "\n\n";
    }
    return out.str();
}

Settings ConfigStore::parse(const std::string& data, const Rect& screen, float dpi_scale) {
    Settings s;
    std::vector<ScrollZone> parsed_zones;
    std::string section;
    int current_zone = -1;

    std::istringstream in(data);
    std::string line;
    while (std::getline(in, line)) {
        line = trim_copy(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            if (section.rfind("zone.", 0) == 0) {
                int idx = parse_int_safe(section.substr(5), -1);
                if (idx >= 0 && idx < 64) {
                    if (static_cast<size_t>(idx) >= parsed_zones.size()) {
                        parsed_zones.resize(static_cast<size_t>(idx) + 1);
                    }
                    current_zone = idx;
                } else {
                    current_zone = -1;
                }
            } else {
                current_zone = -1;
            }
            continue;
        }

        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim_copy(line.substr(0, eq));
        const std::string val = trim_copy(line.substr(eq + 1));

        if (section == "general") {
            if (key == "start_at_login") s.start_at_login = parse_bool_safe(val, s.start_at_login);
            else if (key == "disable_in_fullscreen") s.disable_in_fullscreen = parse_bool_safe(val, s.disable_in_fullscreen);
        } else if (section == "osd") {
            if (key == "enabled") s.osd.enabled = parse_bool_safe(val, s.osd.enabled);
            else if (key == "duration_ms") s.osd.duration_ms = std::clamp(parse_int_safe(val, 1200), 300, 6000);
            else if (key == "position") s.osd.position = static_cast<OsdPosition>(std::clamp(parse_int_safe(val, 0), 0, 7));
            else if (key == "theme") s.osd.theme = static_cast<OsdTheme>(std::clamp(parse_int_safe(val, 0), 0, kOsdThemeCount - 1));
            else if (key == "accent_rgb") s.osd.accent_rgb = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
            else if (key == "hide_in_fullscreen") s.osd.hide_in_fullscreen = parse_bool_safe(val, true);
            else if (key == "show_percentage") s.osd.show_percentage = parse_bool_safe(val, true);
            else if (key == "show_target") s.osd.show_target = parse_bool_safe(val, true);
        } else if (section == "night") {
            if (key == "enabled") s.night_mode.enabled = parse_bool_safe(val, false);
            else if (key == "start_hour") s.night_mode.start_hour = std::clamp(parse_int_safe(val, 22), 0, 23);
            else if (key == "end_hour") s.night_mode.end_hour = std::clamp(parse_int_safe(val, 7), 0, 23);
            else if (key == "max_volume") s.night_mode.max_volume = clamp_volume(parse_float_safe(val, 0.30f));
        } else if (current_zone >= 0) {
            auto& z = parsed_zones[static_cast<size_t>(current_zone)];
            if (key == "id") z.id = val;
            else if (key == "name") z.name = val;
            else if (key == "edge") z.edge = edge_from_string(val);
            else if (key == "x") z.rect.x = parse_int_safe(val, z.rect.x);
            else if (key == "y") z.rect.y = parse_int_safe(val, z.rect.y);
            else if (key == "w") z.rect.width = std::max(16, parse_int_safe(val, z.rect.width));
            else if (key == "h") z.rect.height = std::max(16, parse_int_safe(val, z.rect.height));
            else if (key == "enabled") z.enabled = parse_bool_safe(val, true);
            else if (key == "show_highlight") z.show_highlight = parse_bool_safe(val, false);
            else if (key == "target_kind") z.target_kind = target_kind_from_string(val);
            else if (key == "target_app") z.target_app = val;
            else if (key == "step") z.step = std::clamp(parse_int_safe(val, 2), 1, 25);
            else if (key == "acceleration") z.acceleration = parse_bool_safe(val, false);
            else if (key == "invert") z.invert = parse_bool_safe(val, false);
            else if (key == "middle_click_mute") z.middle_click_mute = parse_bool_safe(val, false);
            else if (key == "min_volume") z.min_volume = clamp_volume(parse_float_safe(val, 0.0f));
            else if (key == "max_volume") z.max_volume = clamp_volume(parse_float_safe(val, 1.0f));
            else if (key == "soft_start_limit") z.soft_start_limit = std::clamp(parse_float_safe(val, 0.0f), 0.0f, 0.5f);
        }
    }

    if (parsed_zones.empty()) {
        return default_settings(screen, dpi_scale);
    }

    // Re-align saved edge dimensions to the active monitor bounds cleanly
    for (auto& z : parsed_zones) {
        if (z.id.empty()) z.id = "zone-1";
        if (z.name.empty()) z.name = "Scroll Area";
        z.rect = align_rect_to_edge(z.edge, z.rect.width, z.rect.height, screen);
    }
    s.zones = std::move(parsed_zones);
    return s;
}

#ifdef _WIN32

std::wstring ConfigStore::config_dir_w() {
    wchar_t* appdata = nullptr;
    std::wstring base = L".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata)) && appdata) {
        base = appdata;
        CoTaskMemFree(appdata);
    }
    return base + L"\\Volume 3";
}

std::wstring ConfigStore::config_path_w() {
    return config_dir_w() + L"\\volume3.ini";
}

std::wstring ConfigStore::logs_dir_w() {
    wchar_t* local = nullptr;
    std::wstring base = L".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local) {
        base = local;
        CoTaskMemFree(local);
    }
    return base + L"\\Volume 3\\logs";
}

Settings ConfigStore::load_or_default(const Rect& screen, float dpi_scale) {
    const std::wstring path = config_path_w();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        Settings def = default_settings(screen, dpi_scale);
        save(def);
        return def;
    }

    LARGE_INTEGER sz{};
    std::string content;
    if (GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < (1024 * 1024)) {
        content.resize(static_cast<size_t>(sz.QuadPart));
        DWORD read_bytes = 0;
        if (!ReadFile(h, content.data(), static_cast<DWORD>(content.size()), &read_bytes, nullptr)) {
            content.clear();
        } else {
            content.resize(read_bytes);
        }
    }
    CloseHandle(h);

    if (content.empty()) {
        return default_settings(screen, dpi_scale);
    }
    return parse(content, screen, dpi_scale);
}

bool ConfigStore::save(const Settings& s) {
    const std::wstring dir = config_dir_w();
    CreateDirectoryW(dir.c_str(), nullptr);

    const std::wstring path = config_path_w();
    const std::string data = serialize(s);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    CloseHandle(h);
    return ok == TRUE && written == data.size();
}

#endif

} // namespace v3
