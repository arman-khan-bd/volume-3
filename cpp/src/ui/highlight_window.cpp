#include "highlight_window.hpp"
#include <algorithm>

namespace v3 {

static const wchar_t* kHighlightClass = L"V3CppZoneHighlight";

static LRESULT CALLBACK highlight_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            if (GetClientRect(hwnd, &rc)) {
                HBRUSH fill = CreateSolidBrush(RGB(24, 130, 200));
                HBRUSH border = CreateSolidBrush(RGB(56, 189, 248));
                FillRect(hdc, &rc, fill);
                FrameRect(hdc, &rc, border);
                RECT inner = rc;
                inner.left += 1;
                inner.top += 1;
                inner.right -= 1;
                inner.bottom -= 1;
                if (inner.right > inner.left && inner.bottom > inner.top) {
                    FrameRect(hdc, &inner, border);
                }
                DeleteObject(fill);
                DeleteObject(border);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

HighlightManager::~HighlightManager() {
    destroy_all();
}

void HighlightManager::ensure_class() {
    if (class_registered_) return;
    WNDCLASSW wc{};
    wc.lpfnWndProc = highlight_wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kHighlightClass;
    RegisterClassW(&wc);
    class_registered_ = true;
}

HWND HighlightManager::create_or_update(const std::string& id, const Rect& rect) {
    ensure_class();
    const int w = std::max(16, rect.width);
    const int h = std::max(16, rect.height);

    auto it = windows_.find(id);
    if (it != windows_.end() && IsWindow(it->second)) {
        SetWindowPos(it->second, HWND_TOPMOST, rect.x, rect.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(it->second, nullptr, TRUE);
        return it->second;
    }

    const DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
    HWND hwnd = CreateWindowExW(
        ex,
        kHighlightClass,
        nullptr,
        WS_POPUP,
        rect.x,
        rect.y,
        w,
        h,
        nullptr,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );
    if (hwnd) {
        SetLayeredWindowAttributes(hwnd, 0, 120, LWA_ALPHA);
        SetWindowPos(hwnd, HWND_TOPMOST, rect.x, rect.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(hwnd, nullptr, TRUE);
        windows_[id] = hwnd;
    }
    return hwnd;
}

void HighlightManager::sync(const std::vector<ScrollZone>& zones) {
    std::vector<std::string> keep;
    for (const auto& z : zones) {
        if (z.enabled && z.show_highlight) {
            keep.push_back(z.id);
        }
    }

    for (auto it = windows_.begin(); it != windows_.end();) {
        const bool needed = std::find(keep.begin(), keep.end(), it->first) != keep.end();
        if (!needed) {
            if (IsWindow(it->second)) DestroyWindow(it->second);
            it = windows_.erase(it);
        } else {
            ++it;
        }
    }

    for (const auto& z : zones) {
        if (z.enabled && z.show_highlight) {
            create_or_update(z.id, z.rect);
        }
    }
}

void HighlightManager::update_rect(const std::string& id, const Rect& rect, bool show) {
    if (!show) {
        auto it = windows_.find(id);
        if (it != windows_.end()) {
            if (IsWindow(it->second)) DestroyWindow(it->second);
            windows_.erase(it);
        }
        return;
    }
    create_or_update(id, rect);
}

void HighlightManager::destroy_all() {
    for (auto& [_, hwnd] : windows_) {
        if (IsWindow(hwnd)) DestroyWindow(hwnd);
    }
    windows_.clear();
}

} // namespace v3
