#include "settings_window.hpp"
#include "../core/config.hpp"

#include <commctrl.h>
#include <psapi.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

namespace v3 {

static const wchar_t* kSettingsClass = L"V3CppSettingsWin";
static constexpr UINT WM_APP_SYNC_VOL = WM_APP + 55;

enum CtrlId : int {
    ID_TAB = 1000,
    ID_HDR_VOL_SLIDER,
    ID_HDR_VOL_LBL,
    ID_HDR_MUTE_BTN,
    ID_HDR_PREVIEW_BTN,

    // Tab 0: Quick Setup
    ID_Q_EDGE_BOTTOM = 1100,
    ID_Q_EDGE_TOP,
    ID_Q_EDGE_LEFT,
    ID_Q_EDGE_RIGHT,
    ID_Q_ENABLE_ZONES,
    ID_Q_SHOW_HIGHLIGHT,
    ID_Q_AUTOSTART,
    ID_Q_SHOW_OSD,
    ID_Q_STATUS_LBL,

    // Tab 1: Scroll Areas
    ID_Z_SELECT_COMBO = 1200,
    ID_Z_ADD_BTN,
    ID_Z_DEL_BTN,
    ID_Z_NAME_EDIT,
    ID_Z_ENABLE_CHK,
    ID_Z_EDGE_BOTTOM,
    ID_Z_EDGE_TOP,
    ID_Z_EDGE_LEFT,
    ID_Z_EDGE_RIGHT,
    ID_Z_SHOW_HIGHLIGHT,
    ID_Z_HEIGHT_SLIDER,
    ID_Z_HEIGHT_EDIT,
    ID_Z_HEIGHT_APPLY,
    ID_Z_CHIP_H_TB,
    ID_Z_CHIP_H_36,
    ID_Z_CHIP_H_HALF,
    ID_Z_CHIP_H_FULL,
    ID_Z_WIDTH_SLIDER,
    ID_Z_WIDTH_EDIT,
    ID_Z_WIDTH_APPLY,
    ID_Z_CHIP_W_36,
    ID_Z_CHIP_W_80,
    ID_Z_CHIP_W_HALF,
    ID_Z_CHIP_W_FULL,
    ID_Z_TARGET_COMBO,
    ID_Z_APP_COMBO,
    ID_Z_STEP_SLIDER,
    ID_Z_STEP_LBL,
    ID_Z_MID_MUTE,
    ID_Z_INVERT,

    // Tab 2: Volume Popup (OSD)
    ID_O_ENABLE = 1300,
    ID_O_THEME_COMBO,
    ID_O_POS_COMBO,
    ID_O_ACCENT_BLUE,
    ID_O_ACCENT_GREEN,
    ID_O_ACCENT_ROSE,
    ID_O_ACCENT_AMBER,
    ID_O_ACCENT_PURPLE,
    ID_O_DUR_SLIDER,
    ID_O_DUR_LBL,
    ID_O_TEST_BTN,

    // Tab 3: Mixer
    ID_M_MASTER_MUTE = 1400,
    ID_M_MASTER_SLIDER,
    ID_M_MASTER_LBL,
    ID_M_MIC_MUTE,
    ID_M_MIC_SLIDER,
    ID_M_MIC_LBL,
    ID_M_APP_COMBO,
    ID_M_APP_MUTE,
    ID_M_APP_SLIDER,
    ID_M_APP_LBL,
    ID_M_APP_ASSIGN,
    ID_M_REFRESH_BTN,

    // Tab 4: Advanced
    ID_A_MIN_SLIDER = 1500,
    ID_A_MIN_LBL,
    ID_A_MAX_SLIDER,
    ID_A_MAX_LBL,
    ID_A_SOFT_COMBO,
    ID_A_ACCEL_CHK,
    ID_A_NIGHT_CHK,
    ID_A_NIGHT_START,
    ID_A_NIGHT_END,
    ID_A_NIGHT_CAP_SLIDER,
    ID_A_NIGHT_CAP_LBL,
    ID_A_NIGHT_APPLY,
    ID_A_FS_PAUSE_CHK,
    ID_A_OSD_FS_HIDE_CHK,
    ID_A_OSD_TARGET_CHK,
    ID_A_OSD_PCT_CHK,
    ID_A_OPEN_LOGS_BTN,
    ID_A_PANIC_BTN,
    ID_A_RESET_BTN,
    ID_A_MEM_LBL,
};

static std::wstring utf8_w(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring out(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), n);
    return out;
}

static std::string wide_u8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string out(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), n, nullptr, nullptr);
    return out;
}

static std::wstring get_ctrl_w(HWND hwnd, int id) {
    HWND c = GetDlgItem(hwnd, id);
    if (!c) return {};
    int len = GetWindowTextLengthW(c);
    std::wstring w(static_cast<size_t>(len + 1), L'\0');
    GetWindowTextW(c, w.data(), len + 1);
    w.resize(static_cast<size_t>(len));
    return w;
}

void SettingsWindow::open(HWND /*owner*/, Settings* settings, WasapiAudioController* audio, SettingsCallbacks cbs) {
    settings_ = settings;
    audio_ = audio;
    cbs_ = std::move(cbs);

    if (hwnd_ && IsWindow(hwnd_)) {
        ShowWindow(hwnd_, SW_RESTORE);
        SetForegroundWindow(hwnd_);
        populate_controls();
        return;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = SettingsWindow::wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101));
    wc.lpszClassName = kSettingsClass;
    RegisterClassW(&wc);

    const float scale = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    const int win_w = static_cast<int>(std::lround(640.0f * scale));
    const int win_h = static_cast<int>(std::lround(560.0f * scale));

    hwnd_ = CreateWindowExW(
        0,
        kSettingsClass,
        L"Volume 3 (C++ Ultra-Light)",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        win_w,
        win_h,
        nullptr,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (hwnd_) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
    }
}

void SettingsWindow::close() {
    if (hwnd_ && IsWindow(hwnd_)) {
        DestroyWindow(hwnd_);
    }
    hwnd_ = nullptr;
}

bool SettingsWindow::is_open() const {
    return hwnd_ != nullptr && IsWindow(hwnd_) != FALSE;
}

void SettingsWindow::notify_volume_changed() {
    if (is_open()) {
        PostMessageW(hwnd_, WM_APP_SYNC_VOL, 0, 0);
    }
}

LRESULT CALLBACK SettingsWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
        case WM_CREATE:
            self->hwnd_ = hwnd;
            self->build_controls(hwnd);
            self->switch_tab(0);
            self->populate_controls();
            return 0;

        case WM_NOTIFY: {
            auto* nm = reinterpret_cast<NMHDR*>(lp);
            if (nm && nm->idFrom == ID_TAB && nm->code == TCN_SELCHANGE) {
                int sel = TabCtrl_GetCurSel(self->tab_ctrl_);
                self->switch_tab(sel);
                self->populate_controls();
            }
            return 0;
        }

        case WM_COMMAND:
            self->handle_command(wp, lp);
            return 0;

        case WM_HSCROLL:
            if (lp) self->handle_hscroll(reinterpret_cast<HWND>(lp), lp);
            return 0;

        case WM_APP_SYNC_VOL: {
            if (!self->audio_) return 0;
            float vol = 0.5f;
            bool muted = false;
            self->audio_->get_volume(TargetKind::Master, "", vol);
            self->audio_->get_mute(TargetKind::Master, "", muted);
            const int pct = static_cast<int>(std::lround(vol * 100.0f));
            self->populating_ = true;
            if (HWND sl = GetDlgItem(hwnd, ID_HDR_VOL_SLIDER)) SendMessageW(sl, TBM_SETPOS, TRUE, pct);
            wchar_t buf[32]{};
            swprintf(buf, 32, L"%d%%", pct);
            SetDlgItemTextW(hwnd, ID_HDR_VOL_LBL, buf);
            SetDlgItemTextW(hwnd, ID_HDR_MUTE_BTN, muted ? L"Unmute" : L"Mute");
            if (self->current_tab_ == 3) {
                if (HWND sl = GetDlgItem(hwnd, ID_M_MASTER_SLIDER)) SendMessageW(sl, TBM_SETPOS, TRUE, pct);
                SetDlgItemTextW(hwnd, ID_M_MASTER_LBL, buf);
                SetDlgItemTextW(hwnd, ID_M_MASTER_MUTE, muted ? L"Unmute" : L"Mute");
            }
            self->populating_ = false;
            return 0;
        }

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            if (self->font_normal_) DeleteObject(self->font_normal_);
            if (self->font_bold_) DeleteObject(self->font_bold_);
            if (self->font_title_) DeleteObject(self->font_title_);
            self->font_normal_ = self->font_bold_ = self->font_title_ = nullptr;
            self->ctrls_.clear();
            self->hwnd_ = nullptr;
            self->tab_ctrl_ = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void SettingsWindow::build_controls(HWND hwnd) {
    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    auto px = [sc](int v) { return static_cast<int>(std::lround(v * sc)); };

    font_normal_ = CreateFontW(px(-13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_bold_ = CreateFontW(px(-13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_title_ = CreateFontW(px(-16), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    auto add = [&](int tab, const wchar_t* cls, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id, HFONT f = nullptr) -> HWND {
        HWND c = CreateWindowExW(
            0,
            cls,
            txt,
            WS_CHILD | WS_VISIBLE | style,
            px(x), px(y), px(w), px(h),
            hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            GetModuleHandleW(nullptr),
            nullptr
        );
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : font_normal_), TRUE);
        ctrls_.push_back({c, tab});
        return c;
    };

    auto add_edit = [&](int tab, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id) -> HWND {
        HWND c = CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, txt, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | style,
                                 px(x), px(y), px(w), px(h), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_normal_), TRUE);
        ctrls_.push_back({c, tab});
        return c;
    };

    auto add_slider = [&](int tab, int x, int y, int w, int h, int id, int min_v, int max_v) -> HWND {
        HWND c = add(tab, TRACKBAR_CLASSW, L"", TBS_HORZ | TBS_NOTICKS, x, y, w, h, id);
        SendMessageW(c, TBM_SETRANGE, TRUE, MAKELPARAM(min_v, max_v));
        return c;
    };

    // Shared Header (-1)
    add(-1, WC_STATICW, L"Volume 3", 0, 14, 12, 120, 24, 0, font_title_);
    add(-1, WC_BUTTONW, L"Mute", BS_PUSHBUTTON, 145, 11, 70, 26, ID_HDR_MUTE_BTN);
    add_slider(-1, 222, 12, 190, 26, ID_HDR_VOL_SLIDER, 0, 100);
    add(-1, WC_STATICW, L"50%", 0, 418, 15, 48, 20, ID_HDR_VOL_LBL, font_bold_);
    add(-1, WC_BUTTONW, L"Show Popup", BS_PUSHBUTTON, 480, 11, 130, 26, ID_HDR_PREVIEW_BTN);

    // Tab Control
    tab_ctrl_ = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                px(12), px(46), px(600), px(468), hwnd,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_TAB)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(tab_ctrl_, WM_SETFONT, reinterpret_cast<WPARAM>(font_bold_), TRUE);

    const wchar_t* tabs[] = {L"Quick Setup", L"Scroll Areas", L"Volume Popup", L"Mixer", L"Advanced"};
    for (int i = 0; i < 5; ++i) {
        TCITEMW tie{};
        tie.mask = TCIF_TEXT;
        tie.pszText = const_cast<wchar_t*>(tabs[i]);
        TabCtrl_InsertItem(tab_ctrl_, i, &tie);
    }

    // ==================== TAB 0: QUICK SETUP ====================
    add(0, WC_STATICW, L"1. Pick Where Scrolling Changes Volume (One Click):", 0, 28, 90, 520, 20, 0, font_bold_);
    add(0, WC_BUTTONW, L"Windows Taskbar (Bottom)", BS_PUSHBUTTON, 28, 118, 275, 40, ID_Q_EDGE_BOTTOM);
    add(0, WC_BUTTONW, L"Top Screen Edge", BS_PUSHBUTTON, 316, 118, 275, 40, ID_Q_EDGE_TOP);
    add(0, WC_BUTTONW, L"Left Screen Edge", BS_PUSHBUTTON, 28, 166, 275, 40, ID_Q_EDGE_LEFT);
    add(0, WC_BUTTONW, L"Right Screen Edge", BS_PUSHBUTTON, 316, 166, 275, 40, ID_Q_EDGE_RIGHT);

    add(0, WC_STATICW, L"2. Everyday Switches:", 0, 28, 226, 400, 20, 0, font_bold_);
    add(0, WC_BUTTONW, L"Enable Scroll Volume Control", BS_AUTOCHECKBOX, 28, 254, 420, 24, ID_Q_ENABLE_ZONES);
    add(0, WC_BUTTONW, L"Show Where Area Is on Screen (Click-Through Highlight)", BS_AUTOCHECKBOX, 28, 284, 520, 24, ID_Q_SHOW_HIGHLIGHT);
    add(0, WC_BUTTONW, L"Start Automatically With Windows", BS_AUTOCHECKBOX, 28, 314, 420, 24, ID_Q_AUTOSTART);
    add(0, WC_BUTTONW, L"Show Volume Popup (OSD) When Scrolling", BS_AUTOCHECKBOX, 28, 344, 420, 24, ID_Q_SHOW_OSD);

    add(0, WC_STATICW, L"Tip: Move your mouse over the chosen edge/taskbar and spin the wheel. Normal clicks still pass straight through.", 0, 28, 392, 560, 40, ID_Q_STATUS_LBL);

    // ==================== TAB 1: SCROLL AREAS ====================
    add(1, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 28, 88, 310, 200, ID_Z_SELECT_COMBO);
    add(1, WC_BUTTONW, L"+ New Area", BS_PUSHBUTTON, 348, 88, 115, 25, ID_Z_ADD_BTN);
    add(1, WC_BUTTONW, L"Delete Area", BS_PUSHBUTTON, 472, 88, 115, 25, ID_Z_DEL_BTN);

    add(1, WC_STATICW, L"Name:", 0, 28, 126, 48, 20, 0);
    add_edit(1, L"", 0, 80, 123, 210, 24, ID_Z_NAME_EDIT);
    add(1, WC_BUTTONW, L"Area Active", BS_AUTOCHECKBOX, 305, 124, 110, 22, ID_Z_ENABLE_CHK);
    add(1, WC_BUTTONW, L"Show Area Highlight", BS_AUTOCHECKBOX, 420, 124, 175, 22, ID_Z_SHOW_HIGHLIGHT);

    add(1, WC_STATICW, L"Screen Position:", 0, 28, 160, 115, 20, 0, font_bold_);
    add(1, WC_BUTTONW, L"Taskbar (Bottom)", BS_AUTORADIOBUTTON | WS_GROUP, 148, 159, 130, 22, ID_Z_EDGE_BOTTOM);
    add(1, WC_BUTTONW, L"Top", BS_AUTORADIOBUTTON, 286, 159, 65, 22, ID_Z_EDGE_TOP);
    add(1, WC_BUTTONW, L"Left", BS_AUTORADIOBUTTON, 360, 159, 65, 22, ID_Z_EDGE_LEFT);
    add(1, WC_BUTTONW, L"Right", BS_AUTORADIOBUTTON, 434, 159, 75, 22, ID_Z_EDGE_RIGHT);

    // Height controls
    add(1, WC_STATICW, L"Height (px):", 0, 28, 194, 85, 20, 0, font_bold_);
    add_slider(1, 115, 190, 320, 26, ID_Z_HEIGHT_SLIDER, 16, 1080);
    add_edit(1, L"48", ES_NUMBER, 442, 192, 60, 22, ID_Z_HEIGHT_EDIT);
    add(1, WC_BUTTONW, L"Apply", BS_PUSHBUTTON, 510, 191, 68, 24, ID_Z_HEIGHT_APPLY);
    add(1, WC_BUTTONW, L"Taskbar Auto", BS_PUSHBUTTON, 115, 222, 100, 22, ID_Z_CHIP_H_TB);
    add(1, WC_BUTTONW, L"Slim (36px)", BS_PUSHBUTTON, 222, 222, 90, 22, ID_Z_CHIP_H_36);
    add(1, WC_BUTTONW, L"Half (50%)", BS_PUSHBUTTON, 319, 222, 85, 22, ID_Z_CHIP_H_HALF);
    add(1, WC_BUTTONW, L"Full Height", BS_PUSHBUTTON, 411, 222, 95, 22, ID_Z_CHIP_H_FULL);

    // Width controls
    add(1, WC_STATICW, L"Width (px):", 0, 28, 258, 85, 20, 0, font_bold_);
    add_slider(1, 115, 254, 320, 26, ID_Z_WIDTH_SLIDER, 16, 1920);
    add_edit(1, L"1920", ES_NUMBER, 442, 256, 60, 22, ID_Z_WIDTH_EDIT);
    add(1, WC_BUTTONW, L"Apply", BS_PUSHBUTTON, 510, 255, 68, 24, ID_Z_WIDTH_APPLY);
    add(1, WC_BUTTONW, L"Slim (36px)", BS_PUSHBUTTON, 115, 286, 90, 22, ID_Z_CHIP_W_36);
    add(1, WC_BUTTONW, L"Medium (80px)", BS_PUSHBUTTON, 212, 286, 105, 22, ID_Z_CHIP_W_80);
    add(1, WC_BUTTONW, L"Half (50%)", BS_PUSHBUTTON, 324, 286, 85, 22, ID_Z_CHIP_W_HALF);
    add(1, WC_BUTTONW, L"Full Width", BS_PUSHBUTTON, 416, 286, 95, 22, ID_Z_CHIP_W_FULL);

    // Sound behavior
    add(1, WC_STATICW, L"Sound Target:", 0, 28, 326, 100, 20, 0, font_bold_);
    add(1, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 134, 323, 210, 150, ID_Z_TARGET_COMBO);
    add(1, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 354, 323, 224, 180, ID_Z_APP_COMBO);

    add(1, WC_STATICW, L"Scroll Step:", 0, 28, 362, 85, 20, 0, font_bold_);
    add_slider(1, 134, 358, 290, 26, ID_Z_STEP_SLIDER, 1, 15);
    add(1, WC_STATICW, L"2%", 0, 434, 362, 50, 20, ID_Z_STEP_LBL, font_bold_);

    add(1, WC_BUTTONW, L"Middle-Click Wheel to Mute / Unmute", BS_AUTOCHECKBOX, 28, 398, 280, 24, ID_Z_MID_MUTE);
    add(1, WC_BUTTONW, L"Flip Scroll Direction (Invert)", BS_AUTOCHECKBOX, 320, 398, 250, 24, ID_Z_INVERT);

    // ==================== TAB 2: VOLUME POPUP (OSD) ====================
    add(2, WC_BUTTONW, L"Show Volume Popup (OSD) On Screen", BS_AUTOCHECKBOX, 28, 92, 340, 24, ID_O_ENABLE, font_bold_);
    add(2, WC_BUTTONW, L"Show Popup Now (Test)", BS_PUSHBUTTON, 415, 90, 170, 28, ID_O_TEST_BTN);

    add(2, WC_STATICW, L"Popup Design Theme:", 0, 28, 134, 150, 20, 0, font_bold_);
    add(2, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 190, 131, 260, 240, ID_O_THEME_COMBO);

    add(2, WC_STATICW, L"Screen Position:", 0, 28, 174, 150, 20, 0, font_bold_);
    add(2, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 190, 171, 260, 240, ID_O_POS_COMBO);

    add(2, WC_STATICW, L"Accent Color:", 0, 28, 214, 150, 20, 0, font_bold_);
    add(2, WC_BUTTONW, L"Sky Blue", BS_PUSHBUTTON, 190, 211, 75, 25, ID_O_ACCENT_BLUE);
    add(2, WC_BUTTONW, L"Emerald", BS_PUSHBUTTON, 270, 211, 75, 25, ID_O_ACCENT_GREEN);
    add(2, WC_BUTTONW, L"Rose Red", BS_PUSHBUTTON, 350, 211, 75, 25, ID_O_ACCENT_ROSE);
    add(2, WC_BUTTONW, L"Amber", BS_PUSHBUTTON, 430, 211, 70, 25, ID_O_ACCENT_AMBER);
    add(2, WC_BUTTONW, L"Purple", BS_PUSHBUTTON, 505, 211, 70, 25, ID_O_ACCENT_PURPLE);

    add(2, WC_STATICW, L"Stay Visible Time:", 0, 28, 258, 150, 20, 0, font_bold_);
    add_slider(2, 190, 254, 290, 26, ID_O_DUR_SLIDER, 400, 4000);
    add(2, WC_STATICW, L"1.2 sec", 0, 490, 258, 80, 20, ID_O_DUR_LBL, font_bold_);

    add(2, WC_STATICW, L"Tip: Selecting any theme, position, or accent color immediately previews the popup on screen.", 0, 28, 304, 540, 36, 0);

    // ==================== TAB 3: MIXER ====================
    add(3, WC_STATICW, L"System Audio & Microphone", 0, 28, 92, 300, 20, 0, font_bold_);
    add(3, WC_BUTTONW, L"Refresh Apps", BS_PUSHBUTTON, 465, 88, 120, 26, ID_M_REFRESH_BTN);

    add(3, WC_STATICW, L"Main Speakers:", 0, 28, 128, 115, 20, 0);
    add(3, WC_BUTTONW, L"Mute", BS_PUSHBUTTON, 150, 125, 70, 25, ID_M_MASTER_MUTE);
    add_slider(3, 228, 125, 280, 26, ID_M_MASTER_SLIDER, 0, 100);
    add(3, WC_STATICW, L"50%", 0, 515, 128, 50, 20, ID_M_MASTER_LBL, font_bold_);

    add(3, WC_STATICW, L"Microphone:", 0, 28, 166, 115, 20, 0);
    add(3, WC_BUTTONW, L"Mute", BS_PUSHBUTTON, 150, 163, 70, 25, ID_M_MIC_MUTE);
    add_slider(3, 228, 163, 280, 26, ID_M_MIC_SLIDER, 0, 100);
    add(3, WC_STATICW, L"100%", 0, 515, 166, 50, 20, ID_M_MIC_LBL, font_bold_);

    add(3, WC_STATICW, L"Running Audio App:", 0, 28, 214, 150, 20, 0, font_bold_);
    add(3, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 28, 240, 320, 220, ID_M_APP_COMBO);
    add(3, WC_BUTTONW, L"Assign to Scroll Area", BS_PUSHBUTTON, 358, 240, 220, 25, ID_M_APP_ASSIGN);
    add(3, WC_BUTTONW, L"Mute App", BS_PUSHBUTTON, 28, 278, 105, 25, ID_M_APP_MUTE);
    add_slider(3, 145, 278, 360, 26, ID_M_APP_SLIDER, 0, 100);
    add(3, WC_STATICW, L"100%", 0, 515, 281, 50, 20, ID_M_APP_LBL, font_bold_);

    // ==================== TAB 4: ADVANCED ====================
    add(4, WC_STATICW, L"Selected Area Safety Limits & Speed Boost", 0, 28, 90, 400, 20, 0, font_bold_);
    add(4, WC_STATICW, L"Min Vol:", 0, 28, 118, 65, 20, 0);
    add_slider(4, 96, 114, 155, 24, ID_A_MIN_SLIDER, 0, 100);
    add(4, WC_STATICW, L"0%", 0, 256, 118, 42, 20, ID_A_MIN_LBL);
    add(4, WC_STATICW, L"Max Vol:", 0, 306, 118, 65, 20, 0);
    add_slider(4, 374, 114, 155, 24, ID_A_MAX_SLIDER, 0, 100);
    add(4, WC_STATICW, L"100%", 0, 535, 118, 45, 20, ID_A_MAX_LBL);

    add(4, WC_STATICW, L"Prevent Sudden Jump:", 0, 28, 152, 145, 20, 0);
    add(4, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 178, 149, 155, 150, ID_A_SOFT_COMBO);
    add(4, WC_BUTTONW, L"Fast Scroll Boost", BS_AUTOCHECKBOX, 355, 150, 220, 22, ID_A_ACCEL_CHK);

    add(4, WC_STATICW, L"Night Quiet Mode (Cap Volume Late Night)", 0, 28, 190, 380, 20, 0, font_bold_);
    add(4, WC_BUTTONW, L"Enable Night Cap", BS_AUTOCHECKBOX, 28, 216, 145, 22, ID_A_NIGHT_CHK);
    add(4, WC_STATICW, L"Start Hr:", 0, 182, 218, 58, 20, 0);
    add_edit(4, L"22", ES_NUMBER, 242, 216, 40, 22, ID_A_NIGHT_START);
    add(4, WC_STATICW, L"End Hr:", 0, 292, 218, 52, 20, 0);
    add_edit(4, L"7", ES_NUMBER, 346, 216, 40, 22, ID_A_NIGHT_END);
    add(4, WC_BUTTONW, L"Set Hours", BS_PUSHBUTTON, 396, 215, 85, 24, ID_A_NIGHT_APPLY);
    add(4, WC_STATICW, L"Night Cap:", 0, 28, 250, 75, 20, 0);
    add_slider(4, 106, 246, 220, 24, ID_A_NIGHT_CAP_SLIDER, 5, 100);
    add(4, WC_STATICW, L"30%", 0, 334, 250, 50, 20, ID_A_NIGHT_CAP_LBL);

    add(4, WC_STATICW, L"Fullscreen & Popup Details", 0, 28, 286, 320, 20, 0, font_bold_);
    add(4, WC_BUTTONW, L"Pause Scroll Areas During Fullscreen Games / Videos", BS_AUTOCHECKBOX, 28, 312, 420, 22, ID_A_FS_PAUSE_CHK);
    add(4, WC_BUTTONW, L"Hide Popup in Fullscreen Apps", BS_AUTOCHECKBOX, 28, 338, 260, 22, ID_A_OSD_FS_HIDE_CHK);
    add(4, WC_BUTTONW, L"Show Target Name in Popup", BS_AUTOCHECKBOX, 300, 338, 250, 22, ID_A_OSD_TARGET_CHK);
    add(4, WC_BUTTONW, L"Show % Number in Popup", BS_AUTOCHECKBOX, 28, 364, 260, 22, ID_A_OSD_PCT_CHK);

    add(4, WC_BUTTONW, L"Open Config Folder", BS_PUSHBUTTON, 28, 402, 160, 28, ID_A_OPEN_LOGS_BTN);
    add(4, WC_BUTTONW, L"Emergency Stop Hooks", BS_PUSHBUTTON, 198, 402, 185, 28, ID_A_PANIC_BTN);
    add(4, WC_BUTTONW, L"Reset Defaults", BS_PUSHBUTTON, 393, 402, 150, 28, ID_A_RESET_BTN);
    add(4, WC_STATICW, L"Process RAM: --", 0, 28, 444, 540, 22, ID_A_MEM_LBL);

    // Populate static combos
    const wchar_t* targets[] = {L"All Computer Sound (Master)", L"Microphone", L"App Under Mouse", L"Specific App"};
    HWND zt = GetDlgItem(hwnd, ID_Z_TARGET_COMBO);
    for (auto* t : targets) SendMessageW(zt, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));

    const wchar_t* themes[] = {
        L"Modern Dark Fluent", L"Volume2 Classic Bar", L"Volume2 Vertical Tower",
        L"Windows 11 Flyout", L"Windows 10 Metro", L"Minimal Compact Pill",
        L"Neon Cyan HUD", L"Glass Blue", L"Amber Studio LED"
    };
    HWND ot = GetDlgItem(hwnd, ID_O_THEME_COMBO);
    for (auto* t : themes) SendMessageW(ot, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));

    const wchar_t* positions[] = {
        L"Top Center", L"Top Left", L"Top Right", L"Bottom Center",
        L"Bottom Left", L"Bottom Right", L"Screen Center", L"Near Mouse Cursor"
    };
    HWND op = GetDlgItem(hwnd, ID_O_POS_COMBO);
    for (auto* p : positions) SendMessageW(op, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p));

    const wchar_t* softs[] = {L"No Limit", L"Max 5% Jump", L"Max 8% Jump", L"Max 10% Jump", L"Max 15% Jump"};
    HWND scmb = GetDlgItem(hwnd, ID_A_SOFT_COMBO);
    for (auto* s : softs) SendMessageW(scmb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
}

void SettingsWindow::switch_tab(int idx) {
    current_tab_ = std::clamp(idx, 0, 4);
    if (tab_ctrl_) TabCtrl_SetCurSel(tab_ctrl_, current_tab_);
    for (const auto& c : ctrls_) {
        if (c.tab == -1) continue;
        ShowWindow(c.hwnd, (c.tab == current_tab_) ? SW_SHOW : SW_HIDE);
    }
    if (current_tab_ == 3) refresh_mixer_apps();
}

void SettingsWindow::refresh_mixer_apps() {
    if (!audio_) return;
    cached_apps_ = audio_->list_apps();

    HWND zApp = GetDlgItem(hwnd_, ID_Z_APP_COMBO);
    HWND mApp = GetDlgItem(hwnd_, ID_M_APP_COMBO);
    SendMessageW(zApp, CB_RESETCONTENT, 0, 0);
    SendMessageW(mApp, CB_RESETCONTENT, 0, 0);

    for (const auto& a : cached_apps_) {
        std::wstring wn = utf8_w(a.name);
        SendMessageW(zApp, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wn.c_str()));
        SendMessageW(mApp, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wn.c_str()));
    }
    if (!cached_apps_.empty()) {
        SendMessageW(mApp, CB_SETCURSEL, 0, 0);
        const int pct = static_cast<int>(std::lround(cached_apps_[0].volume * 100.0f));
        SendMessageW(GetDlgItem(hwnd_, ID_M_APP_SLIDER), TBM_SETPOS, TRUE, pct);
        wchar_t b[16]{};
        swprintf(b, 16, L"%d%%", pct);
        SetDlgItemTextW(hwnd_, ID_M_APP_LBL, b);
        SetDlgItemTextW(hwnd_, ID_M_APP_MUTE, cached_apps_[0].muted ? L"Unmute App" : L"Mute App");
    }
}

void SettingsWindow::populate_controls() {
    if (!hwnd_ || !settings_) return;
    populating_ = true;

    const Rect screen = cbs_.on_get_screen_bounds ? cbs_.on_get_screen_bounds() : Rect{0, 0, 1920, 1080};
    if (selected_zone_ >= static_cast<int>(settings_->zones.size())) {
        selected_zone_ = std::max(0, static_cast<int>(settings_->zones.size()) - 1);
    }

    // Header & Mixer live audio
    float master_vol = 0.5f;
    bool master_mute = false;
    float mic_vol = 1.0f;
    bool mic_mute = false;
    if (audio_) {
        audio_->get_volume(TargetKind::Master, "", master_vol);
        audio_->get_mute(TargetKind::Master, "", master_mute);
        audio_->get_volume(TargetKind::Mic, "", mic_vol);
        audio_->get_mute(TargetKind::Mic, "", mic_mute);
    }
    const int mv_pct = static_cast<int>(std::lround(master_vol * 100.0f));
    const int mic_pct = static_cast<int>(std::lround(mic_vol * 100.0f));
    wchar_t buf[64]{};
    swprintf(buf, 64, L"%d%%", mv_pct);
    SendMessageW(GetDlgItem(hwnd_, ID_HDR_VOL_SLIDER), TBM_SETPOS, TRUE, mv_pct);
    SetDlgItemTextW(hwnd_, ID_HDR_VOL_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_HDR_MUTE_BTN, master_mute ? L"Unmute" : L"Mute");

    SendMessageW(GetDlgItem(hwnd_, ID_M_MASTER_SLIDER), TBM_SETPOS, TRUE, mv_pct);
    SetDlgItemTextW(hwnd_, ID_M_MASTER_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_M_MASTER_MUTE, master_mute ? L"Unmute" : L"Mute");

    swprintf(buf, 64, L"%d%%", mic_pct);
    SendMessageW(GetDlgItem(hwnd_, ID_M_MIC_SLIDER), TBM_SETPOS, TRUE, mic_pct);
    SetDlgItemTextW(hwnd_, ID_M_MIC_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_M_MIC_MUTE, mic_mute ? L"Unmute" : L"Mute");

    // Quick Setup
    bool any_enabled = false;
    for (const auto& z : settings_->zones) {
        if (z.enabled) any_enabled = true;
    }
    CheckDlgButton(hwnd_, ID_Q_ENABLE_ZONES, any_enabled ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd_, ID_Q_SHOW_OSD, settings_->osd.enabled ? BST_CHECKED : BST_UNCHECKED);
    const bool auto_on = cbs_.on_is_autostart ? cbs_.on_is_autostart() : settings_->start_at_login;
    CheckDlgButton(hwnd_, ID_Q_AUTOSTART, auto_on ? BST_CHECKED : BST_UNCHECKED);

    // Zone list
    HWND zCombo = GetDlgItem(hwnd_, ID_Z_SELECT_COMBO);
    SendMessageW(zCombo, CB_RESETCONTENT, 0, 0);
    for (const auto& z : settings_->zones) {
        SendMessageW(zCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_w(z.name).c_str()));
    }
    if (!settings_->zones.empty()) {
        SendMessageW(zCombo, CB_SETCURSEL, selected_zone_, 0);
        const ScrollZone& z = settings_->zones[static_cast<size_t>(selected_zone_)];

        CheckDlgButton(hwnd_, ID_Q_SHOW_HIGHLIGHT, z.show_highlight ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, ID_Z_SHOW_HIGHLIGHT, z.show_highlight ? BST_CHECKED : BST_UNCHECKED);

        SetDlgItemTextW(hwnd_, ID_Z_NAME_EDIT, utf8_w(z.name).c_str());
        CheckDlgButton(hwnd_, ID_Z_ENABLE_CHK, z.enabled ? BST_CHECKED : BST_UNCHECKED);

        CheckRadioButton(hwnd_, ID_Z_EDGE_BOTTOM, ID_Z_EDGE_RIGHT, ID_Z_EDGE_BOTTOM + static_cast<int>(z.edge));

        HWND hSl = GetDlgItem(hwnd_, ID_Z_HEIGHT_SLIDER);
        SendMessageW(hSl, TBM_SETRANGE, TRUE, MAKELPARAM(16, screen.height));
        SendMessageW(hSl, TBM_SETPOS, TRUE, std::clamp(z.rect.height, 16, screen.height));
        swprintf(buf, 64, L"%d", z.rect.height);
        SetDlgItemTextW(hwnd_, ID_Z_HEIGHT_EDIT, buf);

        HWND wSl = GetDlgItem(hwnd_, ID_Z_WIDTH_SLIDER);
        SendMessageW(wSl, TBM_SETRANGE, TRUE, MAKELPARAM(16, screen.width));
        SendMessageW(wSl, TBM_SETPOS, TRUE, std::clamp(z.rect.width, 16, screen.width));
        swprintf(buf, 64, L"%d", z.rect.width);
        SetDlgItemTextW(hwnd_, ID_Z_WIDTH_EDIT, buf);

        SendMessageW(GetDlgItem(hwnd_, ID_Z_TARGET_COMBO), CB_SETCURSEL, static_cast<int>(z.target_kind), 0);
        HWND zApp = GetDlgItem(hwnd_, ID_Z_APP_COMBO);
        ShowWindow(zApp, (current_tab_ == 1 && z.target_kind == TargetKind::App) ? SW_SHOW : SW_HIDE);
        if (z.target_kind == TargetKind::App) {
            if (cached_apps_.empty() && audio_) cached_apps_ = audio_->list_apps();
            SendMessageW(zApp, CB_RESETCONTENT, 0, 0);
            int sel_idx = -1;
            for (size_t i = 0; i < cached_apps_.size(); ++i) {
                SendMessageW(zApp, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_w(cached_apps_[i].name).c_str()));
                if (cached_apps_[i].name == z.target_app) sel_idx = static_cast<int>(i);
            }
            if (sel_idx < 0 && !z.target_app.empty()) {
                SendMessageW(zApp, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_w(z.target_app).c_str()));
                sel_idx = static_cast<int>(cached_apps_.size());
            }
            if (sel_idx >= 0) SendMessageW(zApp, CB_SETCURSEL, sel_idx, 0);
        }

        SendMessageW(GetDlgItem(hwnd_, ID_Z_STEP_SLIDER), TBM_SETPOS, TRUE, z.step);
        swprintf(buf, 64, L"%d%%", z.step);
        SetDlgItemTextW(hwnd_, ID_Z_STEP_LBL, buf);
        CheckDlgButton(hwnd_, ID_Z_MID_MUTE, z.middle_click_mute ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hwnd_, ID_Z_INVERT, z.invert ? BST_CHECKED : BST_UNCHECKED);

        // Advanced per-zone
        const int min_p = static_cast<int>(std::lround(z.min_volume * 100.0f));
        const int max_p = static_cast<int>(std::lround(z.max_volume * 100.0f));
        SendMessageW(GetDlgItem(hwnd_, ID_A_MIN_SLIDER), TBM_SETPOS, TRUE, min_p);
        SendMessageW(GetDlgItem(hwnd_, ID_A_MAX_SLIDER), TBM_SETPOS, TRUE, max_p);
        swprintf(buf, 64, L"%d%%", min_p);
        SetDlgItemTextW(hwnd_, ID_A_MIN_LBL, buf);
        swprintf(buf, 64, L"%d%%", max_p);
        SetDlgItemTextW(hwnd_, ID_A_MAX_LBL, buf);

        int soft_idx = 0;
        if (z.soft_start_limit > 0.001f) {
            if (z.soft_start_limit <= 0.06f) soft_idx = 1;
            else if (z.soft_start_limit <= 0.09f) soft_idx = 2;
            else if (z.soft_start_limit <= 0.12f) soft_idx = 3;
            else soft_idx = 4;
        }
        SendMessageW(GetDlgItem(hwnd_, ID_A_SOFT_COMBO), CB_SETCURSEL, soft_idx, 0);
        CheckDlgButton(hwnd_, ID_A_ACCEL_CHK, z.acceleration ? BST_CHECKED : BST_UNCHECKED);
    }

    // Volume Popup tab
    CheckDlgButton(hwnd_, ID_O_ENABLE, settings_->osd.enabled ? BST_CHECKED : BST_UNCHECKED);
    SendMessageW(GetDlgItem(hwnd_, ID_O_THEME_COMBO), CB_SETCURSEL, static_cast<int>(settings_->osd.theme), 0);
    SendMessageW(GetDlgItem(hwnd_, ID_O_POS_COMBO), CB_SETCURSEL, static_cast<int>(settings_->osd.position), 0);
    SendMessageW(GetDlgItem(hwnd_, ID_O_DUR_SLIDER), TBM_SETPOS, TRUE, settings_->osd.duration_ms);
    swprintf(buf, 64, L"%.1f sec", settings_->osd.duration_ms / 1000.0f);
    SetDlgItemTextW(hwnd_, ID_O_DUR_LBL, buf);

    // Advanced Night & Global
    CheckDlgButton(hwnd_, ID_A_NIGHT_CHK, settings_->night_mode.enabled ? BST_CHECKED : BST_UNCHECKED);
    swprintf(buf, 64, L"%d", settings_->night_mode.start_hour);
    SetDlgItemTextW(hwnd_, ID_A_NIGHT_START, buf);
    swprintf(buf, 64, L"%d", settings_->night_mode.end_hour);
    SetDlgItemTextW(hwnd_, ID_A_NIGHT_END, buf);
    const int ncap = static_cast<int>(std::lround(settings_->night_mode.max_volume * 100.0f));
    SendMessageW(GetDlgItem(hwnd_, ID_A_NIGHT_CAP_SLIDER), TBM_SETPOS, TRUE, ncap);
    swprintf(buf, 64, L"%d%%", ncap);
    SetDlgItemTextW(hwnd_, ID_A_NIGHT_CAP_LBL, buf);

    CheckDlgButton(hwnd_, ID_A_FS_PAUSE_CHK, settings_->disable_in_fullscreen ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd_, ID_A_OSD_FS_HIDE_CHK, settings_->osd.hide_in_fullscreen ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd_, ID_A_OSD_TARGET_CHK, settings_->osd.show_target ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd_, ID_A_OSD_PCT_CHK, settings_->osd.show_percentage ? BST_CHECKED : BST_UNCHECKED);

    const bool panicked = cbs_.on_is_panic ? cbs_.on_is_panic() : false;
    SetDlgItemTextW(hwnd_, ID_A_PANIC_BTN, panicked ? L"Resume Mouse Hooks" : L"Emergency Stop Hooks");

    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        const double mb = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        swprintf(buf, 64, L"Current RAM usage (with Settings open): %.1f MB (Pure Win32 C++)", mb);
        SetDlgItemTextW(hwnd_, ID_A_MEM_LBL, buf);
    }

    populating_ = false;
}

void SettingsWindow::apply_edge_to_selected(ScreenEdge edge) {
    if (!settings_ || settings_->zones.empty()) return;
    const Rect screen = cbs_.on_get_screen_bounds ? cbs_.on_get_screen_bounds() : Rect{0, 0, 1920, 1080};
    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;

    auto& z = settings_->zones[static_cast<size_t>(selected_zone_)];
    const ScreenEdge prev = z.edge;
    z.edge = edge;
    z.enabled = true;

    int w = z.rect.width;
    int h = z.rect.height;
    if (edge == ScreenEdge::Bottom && prev != ScreenEdge::Bottom) {
        w = screen.width;
        h = static_cast<int>(std::lround(48.0f * sc));
        z.name = "Windows Taskbar";
    } else if (edge == ScreenEdge::Top && prev != ScreenEdge::Top) {
        w = screen.width;
        h = static_cast<int>(std::lround(36.0f * sc));
        z.name = "Top Screen Edge";
    } else if (edge == ScreenEdge::Left && prev != ScreenEdge::Left) {
        w = static_cast<int>(std::lround(36.0f * sc));
        h = screen.height;
        z.name = "Left Screen Edge";
    } else if (edge == ScreenEdge::Right && prev != ScreenEdge::Right) {
        w = static_cast<int>(std::lround(36.0f * sc));
        h = screen.height;
        z.name = "Right Screen Edge";
    }

    z.rect = align_rect_to_edge(edge, w, h, screen);
    if (cbs_.on_save) cbs_.on_save(*settings_);
    populate_controls();
}

void SettingsWindow::update_selected_dimensions(int w, int h, bool save_disk) {
    if (!settings_ || settings_->zones.empty()) return;
    const Rect screen = cbs_.on_get_screen_bounds ? cbs_.on_get_screen_bounds() : Rect{0, 0, 1920, 1080};
    auto& z = settings_->zones[static_cast<size_t>(selected_zone_)];
    z.rect = align_rect_to_edge(z.edge, w, h, screen);

    if (cbs_.on_live_rect) cbs_.on_live_rect(z.id, z.rect, z.enabled && z.show_highlight);
    if (save_disk && cbs_.on_save) {
        cbs_.on_save(*settings_);
        populate_controls();
    }
}

void SettingsWindow::handle_command(WPARAM wp, LPARAM /*lp*/) {
    if (populating_ || !settings_) return;
    const int id = LOWORD(wp);
    const int code = HIWORD(wp);

    const Rect screen = cbs_.on_get_screen_bounds ? cbs_.on_get_screen_bounds() : Rect{0, 0, 1920, 1080};
    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;

    switch (id) {
        case ID_HDR_MUTE_BTN:
        case ID_M_MASTER_MUTE:
            if (audio_) {
                bool m = false;
                audio_->get_mute(TargetKind::Master, "", m);
                audio_->set_mute(TargetKind::Master, "", !m);
                notify_volume_changed();
            }
            return;

        case ID_HDR_PREVIEW_BTN:
        case ID_O_TEST_BTN:
            if (cbs_.on_preview_osd) cbs_.on_preview_osd();
            return;

        case ID_Q_EDGE_BOTTOM:
        case ID_Z_EDGE_BOTTOM: apply_edge_to_selected(ScreenEdge::Bottom); return;
        case ID_Q_EDGE_TOP:
        case ID_Z_EDGE_TOP: apply_edge_to_selected(ScreenEdge::Top); return;
        case ID_Q_EDGE_LEFT:
        case ID_Z_EDGE_LEFT: apply_edge_to_selected(ScreenEdge::Left); return;
        case ID_Q_EDGE_RIGHT:
        case ID_Z_EDGE_RIGHT: apply_edge_to_selected(ScreenEdge::Right); return;

        case ID_Q_ENABLE_ZONES: {
            const bool on = IsDlgButtonChecked(hwnd_, ID_Q_ENABLE_ZONES) == BST_CHECKED;
            for (auto& z : settings_->zones) z.enabled = on;
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }
        case ID_Q_SHOW_HIGHLIGHT:
        case ID_Z_SHOW_HIGHLIGHT: {
            if (settings_->zones.empty()) return;
            const bool show = IsDlgButtonChecked(hwnd_, id) == BST_CHECKED;
            settings_->zones[static_cast<size_t>(selected_zone_)].show_highlight = show;
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }
        case ID_Q_AUTOSTART: {
            const bool on = IsDlgButtonChecked(hwnd_, ID_Q_AUTOSTART) == BST_CHECKED;
            settings_->start_at_login = on;
            if (cbs_.on_set_autostart) cbs_.on_set_autostart(on);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            return;
        }
        case ID_Q_SHOW_OSD:
        case ID_O_ENABLE: {
            const bool on = IsDlgButtonChecked(hwnd_, id) == BST_CHECKED;
            settings_->osd.enabled = on;
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }

        // Scroll Areas controls
        case ID_Z_SELECT_COMBO:
            if (code == CBN_SELCHANGE) {
                selected_zone_ = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_Z_SELECT_COMBO), CB_GETCURSEL, 0, 0));
                populate_controls();
            }
            return;

        case ID_Z_ADD_BTN: {
            const ScreenEdge edges[4] = {ScreenEdge::Bottom, ScreenEdge::Top, ScreenEdge::Left, ScreenEdge::Right};
            const ScreenEdge ne = edges[settings_->zones.size() % 4];
            ScrollZone nz;
            nz.id = "zone-" + std::to_string(GetTickCount64());
            nz.edge = ne;
            nz.name = (ne == ScreenEdge::Bottom) ? "Windows Taskbar"
                    : (ne == ScreenEdge::Top) ? "Top Screen Edge"
                    : (ne == ScreenEdge::Left) ? "Left Screen Edge" : "Right Screen Edge";
            const int dw = (ne == ScreenEdge::Bottom || ne == ScreenEdge::Top) ? screen.width : static_cast<int>(std::lround(36.0f * sc));
            const int dh = (ne == ScreenEdge::Bottom) ? static_cast<int>(std::lround(48.0f * sc))
                         : (ne == ScreenEdge::Top) ? static_cast<int>(std::lround(36.0f * sc)) : screen.height;
            nz.rect = align_rect_to_edge(ne, dw, dh, screen);
            settings_->zones.push_back(nz);
            selected_zone_ = static_cast<int>(settings_->zones.size()) - 1;
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }
        case ID_Z_DEL_BTN:
            if (settings_->zones.size() > 1) {
                settings_->zones.erase(settings_->zones.begin() + selected_zone_);
                selected_zone_ = std::max(0, selected_zone_ - 1);
                if (cbs_.on_save) cbs_.on_save(*settings_);
                populate_controls();
            } else {
                MessageBoxW(hwnd_, L"At least one scroll area is required.", L"Volume 3", MB_ICONINFORMATION);
            }
            return;

        case ID_Z_NAME_EDIT:
            if (code == EN_KILLFOCUS && !settings_->zones.empty()) {
                std::string nm = wide_u8(get_ctrl_w(hwnd_, ID_Z_NAME_EDIT));
                if (!nm.empty()) {
                    settings_->zones[static_cast<size_t>(selected_zone_)].name = nm;
                    if (cbs_.on_save) cbs_.on_save(*settings_);
                    populate_controls();
                }
            }
            return;

        case ID_Z_ENABLE_CHK:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].enabled = (IsDlgButtonChecked(hwnd_, ID_Z_ENABLE_CHK) == BST_CHECKED);
                if (cbs_.on_save) cbs_.on_save(*settings_);
                populate_controls();
            }
            return;

        case ID_Z_HEIGHT_APPLY:
            if (!settings_->zones.empty()) {
                int h = std::max(16, _wtoi(get_ctrl_w(hwnd_, ID_Z_HEIGHT_EDIT).c_str()));
                update_selected_dimensions(settings_->zones[static_cast<size_t>(selected_zone_)].rect.width, h, true);
            }
            return;
        case ID_Z_WIDTH_APPLY:
            if (!settings_->zones.empty()) {
                int w = std::max(16, _wtoi(get_ctrl_w(hwnd_, ID_Z_WIDTH_EDIT).c_str()));
                update_selected_dimensions(w, settings_->zones[static_cast<size_t>(selected_zone_)].rect.height, true);
            }
            return;

        case ID_Z_CHIP_H_TB: update_selected_dimensions(settings_->zones[static_cast<size_t>(selected_zone_)].rect.width, static_cast<int>(std::lround(48.0f * sc)), true); return;
        case ID_Z_CHIP_H_36: update_selected_dimensions(settings_->zones[static_cast<size_t>(selected_zone_)].rect.width, static_cast<int>(std::lround(36.0f * sc)), true); return;
        case ID_Z_CHIP_H_HALF: update_selected_dimensions(settings_->zones[static_cast<size_t>(selected_zone_)].rect.width, screen.height / 2, true); return;
        case ID_Z_CHIP_H_FULL: update_selected_dimensions(settings_->zones[static_cast<size_t>(selected_zone_)].rect.width, screen.height, true); return;

        case ID_Z_CHIP_W_36: update_selected_dimensions(static_cast<int>(std::lround(36.0f * sc)), settings_->zones[static_cast<size_t>(selected_zone_)].rect.height, true); return;
        case ID_Z_CHIP_W_80: update_selected_dimensions(static_cast<int>(std::lround(80.0f * sc)), settings_->zones[static_cast<size_t>(selected_zone_)].rect.height, true); return;
        case ID_Z_CHIP_W_HALF: update_selected_dimensions(screen.width / 2, settings_->zones[static_cast<size_t>(selected_zone_)].rect.height, true); return;
        case ID_Z_CHIP_W_FULL: update_selected_dimensions(screen.width, settings_->zones[static_cast<size_t>(selected_zone_)].rect.height, true); return;

        case ID_Z_TARGET_COMBO:
            if (code == CBN_SELCHANGE && !settings_->zones.empty()) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_Z_TARGET_COMBO), CB_GETCURSEL, 0, 0));
                auto& z = settings_->zones[static_cast<size_t>(selected_zone_)];
                z.target_kind = static_cast<TargetKind>(std::clamp(sel, 0, 3));
                if (z.target_kind == TargetKind::App) {
                    if (cached_apps_.empty() && audio_) cached_apps_ = audio_->list_apps();
                    if (!cached_apps_.empty() && z.target_app.empty()) z.target_app = cached_apps_[0].name;
                }
                if (cbs_.on_save) cbs_.on_save(*settings_);
                populate_controls();
            }
            return;

        case ID_Z_APP_COMBO:
            if (code == CBN_SELCHANGE && !settings_->zones.empty()) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_Z_APP_COMBO), CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(cached_apps_.size())) {
                    settings_->zones[static_cast<size_t>(selected_zone_)].target_app = cached_apps_[static_cast<size_t>(sel)].name;
                    if (cbs_.on_save) cbs_.on_save(*settings_);
                }
            }
            return;

        case ID_Z_MID_MUTE:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].middle_click_mute = (IsDlgButtonChecked(hwnd_, ID_Z_MID_MUTE) == BST_CHECKED);
                if (cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;
        case ID_Z_INVERT:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].invert = (IsDlgButtonChecked(hwnd_, ID_Z_INVERT) == BST_CHECKED);
                if (cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;

        // Volume Popup tab
        case ID_O_THEME_COMBO:
            if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_O_THEME_COMBO), CB_GETCURSEL, 0, 0));
                settings_->osd.theme = static_cast<OsdTheme>(std::clamp(sel, 0, 8));
                if (cbs_.on_save) cbs_.on_save(*settings_);
                if (cbs_.on_preview_osd) cbs_.on_preview_osd();
            }
            return;
        case ID_O_POS_COMBO:
            if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_O_POS_COMBO), CB_GETCURSEL, 0, 0));
                settings_->osd.position = static_cast<OsdPosition>(std::clamp(sel, 0, 7));
                if (cbs_.on_save) cbs_.on_save(*settings_);
                if (cbs_.on_preview_osd) cbs_.on_preview_osd();
            }
            return;
        case ID_O_ACCENT_BLUE: settings_->osd.accent_rgb = 0x38BDF8; if (cbs_.on_save) cbs_.on_save(*settings_); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_GREEN: settings_->osd.accent_rgb = 0x10B981; if (cbs_.on_save) cbs_.on_save(*settings_); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_ROSE: settings_->osd.accent_rgb = 0xF43F5E; if (cbs_.on_save) cbs_.on_save(*settings_); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_AMBER: settings_->osd.accent_rgb = 0xF59E0B; if (cbs_.on_save) cbs_.on_save(*settings_); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_PURPLE: settings_->osd.accent_rgb = 0x8B5CF6; if (cbs_.on_save) cbs_.on_save(*settings_); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;

        // Mixer tab
        case ID_M_REFRESH_BTN: refresh_mixer_apps(); return;
        case ID_M_MIC_MUTE:
            if (audio_) {
                bool m = false;
                audio_->get_mute(TargetKind::Mic, "", m);
                audio_->set_mute(TargetKind::Mic, "", !m);
                populate_controls();
            }
            return;
        case ID_M_APP_COMBO:
            if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_M_APP_COMBO), CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(cached_apps_.size())) {
                    const auto& a = cached_apps_[static_cast<size_t>(sel)];
                    const int pct = static_cast<int>(std::lround(a.volume * 100.0f));
                    SendMessageW(GetDlgItem(hwnd_, ID_M_APP_SLIDER), TBM_SETPOS, TRUE, pct);
                    wchar_t b[16]{};
                    swprintf(b, 16, L"%d%%", pct);
                    SetDlgItemTextW(hwnd_, ID_M_APP_LBL, b);
                    SetDlgItemTextW(hwnd_, ID_M_APP_MUTE, a.muted ? L"Unmute App" : L"Mute App");
                }
            }
            return;
        case ID_M_APP_MUTE:
            if (audio_) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_M_APP_COMBO), CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(cached_apps_.size())) {
                    auto& a = cached_apps_[static_cast<size_t>(sel)];
                    a.muted = !a.muted;
                    audio_->set_mute(TargetKind::App, a.name, a.muted);
                    SetDlgItemTextW(hwnd_, ID_M_APP_MUTE, a.muted ? L"Unmute App" : L"Mute App");
                }
            }
            return;
        case ID_M_APP_ASSIGN:
            if (!settings_->zones.empty()) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_M_APP_COMBO), CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(cached_apps_.size())) {
                    auto& z = settings_->zones[static_cast<size_t>(selected_zone_)];
                    z.target_kind = TargetKind::App;
                    z.target_app = cached_apps_[static_cast<size_t>(sel)].name;
                    z.name = z.target_app + " Volume";
                    if (cbs_.on_save) cbs_.on_save(*settings_);
                    switch_tab(1);
                    populate_controls();
                }
            }
            return;

        // Advanced tab
        case ID_A_SOFT_COMBO:
            if (code == CBN_SELCHANGE && !settings_->zones.empty()) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_A_SOFT_COMBO), CB_GETCURSEL, 0, 0));
                const float vals[] = {0.0f, 0.05f, 0.08f, 0.10f, 0.15f};
                settings_->zones[static_cast<size_t>(selected_zone_)].soft_start_limit = vals[std::clamp(sel, 0, 4)];
                if (cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;
        case ID_A_ACCEL_CHK:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].acceleration = (IsDlgButtonChecked(hwnd_, ID_A_ACCEL_CHK) == BST_CHECKED);
                if (cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;
        case ID_A_NIGHT_CHK:
            settings_->night_mode.enabled = (IsDlgButtonChecked(hwnd_, ID_A_NIGHT_CHK) == BST_CHECKED);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            return;
        case ID_A_NIGHT_APPLY:
            settings_->night_mode.start_hour = std::clamp(_wtoi(get_ctrl_w(hwnd_, ID_A_NIGHT_START).c_str()), 0, 23);
            settings_->night_mode.end_hour = std::clamp(_wtoi(get_ctrl_w(hwnd_, ID_A_NIGHT_END).c_str()), 0, 23);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        case ID_A_FS_PAUSE_CHK:
            settings_->disable_in_fullscreen = (IsDlgButtonChecked(hwnd_, ID_A_FS_PAUSE_CHK) == BST_CHECKED);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            return;
        case ID_A_OSD_FS_HIDE_CHK:
            settings_->osd.hide_in_fullscreen = (IsDlgButtonChecked(hwnd_, ID_A_OSD_FS_HIDE_CHK) == BST_CHECKED);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            return;
        case ID_A_OSD_TARGET_CHK:
            settings_->osd.show_target = (IsDlgButtonChecked(hwnd_, ID_A_OSD_TARGET_CHK) == BST_CHECKED);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            return;
        case ID_A_OSD_PCT_CHK:
            settings_->osd.show_percentage = (IsDlgButtonChecked(hwnd_, ID_A_OSD_PCT_CHK) == BST_CHECKED);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            return;
        case ID_A_OPEN_LOGS_BTN: {
            const std::wstring dir = ConfigStore::config_dir_w();
            CreateDirectoryW(dir.c_str(), nullptr);
            ShellExecuteW(hwnd_, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        case ID_A_PANIC_BTN:
            if (cbs_.on_toggle_panic) cbs_.on_toggle_panic();
            populate_controls();
            return;
        case ID_A_RESET_BTN:
            if (MessageBoxW(hwnd_, L"Reset all Volume 3 settings to default?", L"Reset", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                if (cbs_.on_reset_defaults) cbs_.on_reset_defaults();
                populate_controls();
            }
            return;
    }
}

void SettingsWindow::handle_hscroll(HWND slider, LPARAM lp) {
    if (populating_ || !settings_) return;
    const int id = GetDlgCtrlID(slider);
    const int pos = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
    const bool finished = (LOWORD(lp) == TB_ENDTRACK);
    wchar_t buf[32]{};

    switch (id) {
        case ID_HDR_VOL_SLIDER:
        case ID_M_MASTER_SLIDER:
            if (audio_) audio_->set_volume(TargetKind::Master, "", pos / 100.0f);
            notify_volume_changed();
            return;

        case ID_M_MIC_SLIDER:
            if (audio_) audio_->set_volume(TargetKind::Mic, "", pos / 100.0f);
            swprintf(buf, 32, L"%d%%", pos);
            SetDlgItemTextW(hwnd_, ID_M_MIC_LBL, buf);
            return;

        case ID_M_APP_SLIDER: {
            int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_M_APP_COMBO), CB_GETCURSEL, 0, 0));
            if (audio_ && sel >= 0 && sel < static_cast<int>(cached_apps_.size())) {
                cached_apps_[static_cast<size_t>(sel)].volume = pos / 100.0f;
                audio_->set_volume(TargetKind::App, cached_apps_[static_cast<size_t>(sel)].name, pos / 100.0f);
            }
            swprintf(buf, 32, L"%d%%", pos);
            SetDlgItemTextW(hwnd_, ID_M_APP_LBL, buf);
            return;
        }

        case ID_Z_HEIGHT_SLIDER:
            if (!settings_->zones.empty()) {
                swprintf(buf, 32, L"%d", pos);
                populating_ = true;
                SetDlgItemTextW(hwnd_, ID_Z_HEIGHT_EDIT, buf);
                populating_ = false;
                update_selected_dimensions(settings_->zones[static_cast<size_t>(selected_zone_)].rect.width, pos, finished);
            }
            return;

        case ID_Z_WIDTH_SLIDER:
            if (!settings_->zones.empty()) {
                swprintf(buf, 32, L"%d", pos);
                populating_ = true;
                SetDlgItemTextW(hwnd_, ID_Z_WIDTH_EDIT, buf);
                populating_ = false;
                update_selected_dimensions(pos, settings_->zones[static_cast<size_t>(selected_zone_)].rect.height, finished);
            }
            return;

        case ID_Z_STEP_SLIDER:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].step = pos;
                swprintf(buf, 32, L"%d%%", pos);
                SetDlgItemTextW(hwnd_, ID_Z_STEP_LBL, buf);
                if (finished && cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;

        case ID_O_DUR_SLIDER:
            settings_->osd.duration_ms = pos;
            swprintf(buf, 32, L"%.1f sec", pos / 1000.0f);
            SetDlgItemTextW(hwnd_, ID_O_DUR_LBL, buf);
            if (finished && cbs_.on_save) cbs_.on_save(*settings_);
            return;

        case ID_A_MIN_SLIDER:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].min_volume = pos / 100.0f;
                swprintf(buf, 32, L"%d%%", pos);
                SetDlgItemTextW(hwnd_, ID_A_MIN_LBL, buf);
                if (finished && cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;

        case ID_A_MAX_SLIDER:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].max_volume = pos / 100.0f;
                swprintf(buf, 32, L"%d%%", pos);
                SetDlgItemTextW(hwnd_, ID_A_MAX_LBL, buf);
                if (finished && cbs_.on_save) cbs_.on_save(*settings_);
            }
            return;

        case ID_A_NIGHT_CAP_SLIDER:
            settings_->night_mode.max_volume = pos / 100.0f;
            swprintf(buf, 32, L"%d%%", pos);
            SetDlgItemTextW(hwnd_, ID_A_NIGHT_CAP_LBL, buf);
            if (finished && cbs_.on_save) cbs_.on_save(*settings_);
            return;
    }
}

} // namespace v3
