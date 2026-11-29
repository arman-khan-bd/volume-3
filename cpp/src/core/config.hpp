#pragma once

#include "types.hpp"
#include <string>

namespace v3 {

class ConfigStore {
public:
    static Settings default_settings(const Rect& screen = {0, 0, 1920, 1080}, float dpi_scale = 1.0f);
    static std::string serialize(const Settings& s);
    static Settings parse(const std::string& data, const Rect& screen = {0, 0, 1920, 1080}, float dpi_scale = 1.0f);

#ifdef _WIN32
    static std::wstring config_dir_w();
    static std::wstring config_path_w();
    static std::wstring logs_dir_w();
    static Settings load_or_default(const Rect& screen, float dpi_scale);
    static bool save(const Settings& s);
#endif
};

} // namespace v3
