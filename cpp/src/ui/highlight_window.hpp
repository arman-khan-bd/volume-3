#pragma once

#include "../core/types.hpp"
#include <unordered_map>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace v3 {

/// Manages native click-through layered highlight windows on the UI thread (~4 KB RAM each).
class HighlightManager {
public:
    ~HighlightManager();

    void sync(const std::vector<ScrollZone>& zones);
    void update_rect(const std::string& id, const Rect& rect, bool show);
    void destroy_all();

private:
    void ensure_class();
    HWND create_or_update(const std::string& id, const Rect& rect);

    bool class_registered_ = false;
    std::unordered_map<std::string, HWND> windows_;
};

} // namespace v3
