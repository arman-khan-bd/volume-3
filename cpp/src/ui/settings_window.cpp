#include "settings_window.hpp"
#include "osd_window.hpp"
#include "../core/config.hpp"

#include <commctrl.h>
#include <psapi.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace v3 {

static const wchar_t* kSettingsClass = L"V3CppSettingsWin";
static const wchar_t* kGalleryScrollClass = L"V3CppGalleryViewport";
static constexpr UINT WM_APP_SYNC_VOL = WM_APP + 55;
static constexpr int kNavTabCount = 6;

// Web3 Obsidian + Cyber-Neon Palette
static constexpr COLORREF COL_BG        = RGB(11, 15, 25);   // #0B0F19
static constexpr COLORREF COL_SIDEBAR   = RGB(8, 12, 20);    // #080C14
static constexpr COLORREF COL_CARD      = RGB(17, 24, 39);   // #111827
static constexpr COLORREF COL_CARD_BDR  = RGB(34, 48, 74);   // #22304A
static constexpr COLORREF COL_INPUT     = RGB(14, 21, 37);   // #0E1525
static constexpr COLORREF COL_BTN       = RGB(24, 34, 56);   // #182238
static constexpr COLORREF COL_BTN_HOV   = RGB(33, 46, 76);   // #212E4C
static constexpr COLORREF COL_ACCENT    = RGB(56, 189, 248); // #38BDF8
static constexpr COLORREF COL_INDIGO    = RGB(129, 140, 248);// #818CF8
static constexpr COLORREF COL_TEXT      = RGB(241, 245, 249);// #F1F5F9
static constexpr COLORREF COL_MUTED     = RGB(148, 163, 184);// #94A3B8
static constexpr COLORREF COL_DANGER    = RGB(239, 68, 68);  // #EF4444
static constexpr COLORREF COL_DARK_TXT  = RGB(8, 12, 20);

enum CtrlId : int {
    // Shared Header + Left Sidebar (-1)
    ID_NAV_QUICK = 900,
    ID_NAV_AREAS,
    ID_NAV_POPUP,
    ID_NAV_GALLERY,
    ID_NAV_MIXER,
    ID_NAV_ADVANCED,

    ID_HDR_VOL_SLIDER = 1001,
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
    ID_O_ACCENT_INDIGO,
    ID_O_ACCENT_GREEN,
    ID_O_ACCENT_ROSE,
    ID_O_ACCENT_AMBER,
    ID_O_ACCENT_PURPLE,
    ID_O_DUR_SLIDER,
    ID_O_DUR_LBL,
    ID_O_TEST_BTN,
    ID_O_FS_HIDE_CHK,
    ID_O_TARGET_CHK,
    ID_O_PCT_CHK,

    // Tab 3: OSD Gallery (Single Scrollable Page — All Themes)
    ID_G_VOL_SLIDER = 1350,
    ID_G_VOL_LBL,
    ID_G_MUTE_BTN,
    ID_G_POP_BTN,
    ID_G_INFO_LBL,
    ID_G_CARD_0 = 1360, // .. ID_G_CARD_0 + kOsdThemeCount - 1

    // Tab 4: Audio Mixer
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

    // Tab 5: Advanced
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
    ID_A_OPEN_LOGS_BTN,
    ID_A_PANIC_BTN,
    ID_A_RESET_BTN,
    ID_A_MEM_LBL,
};

enum CtrlKind : LONG_PTR {
    KIND_NONE = 0,
    KIND_TOGGLE = 1,
    KIND_RADIO = 2,
    KIND_PILL_BTN = 3,
    KIND_ACCENT_BTN = 4,
    KIND_PRIMARY_BTN = 5,
    KIND_DANGER_BTN = 6,
    KIND_NAV_BTN = 7,
    KIND_GALLERY_CARD = 8,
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

static void set_ctrl_meta(HWND c, CtrlKind kind, LONG_PTR data = 0) {
    // Store kind in low 16 bits and state/accent in upper bits
    SetWindowLongPtrW(c, GWLP_USERDATA, (data << 8) | (kind & 0xFF));
}

static CtrlKind get_ctrl_kind(HWND c) {
    return static_cast<CtrlKind>(GetWindowLongPtrW(c, GWLP_USERDATA) & 0xFF);
}

static LONG_PTR get_ctrl_data(HWND c) {
    return GetWindowLongPtrW(c, GWLP_USERDATA) >> 8;
}

static void set_owner_toggle(HWND parent, int id, bool checked) {
    if (HWND c = GetDlgItem(parent, id)) {
        const CtrlKind k = get_ctrl_kind(c);
        set_ctrl_meta(c, k, checked ? 1 : 0);
        InvalidateRect(c, nullptr, FALSE);
    }
}

static bool get_owner_toggle(HWND parent, int id) {
    if (HWND c = GetDlgItem(parent, id)) {
        return get_ctrl_data(c) != 0;
    }
    return false;
}

static void apply_dark_window_chrome(HWND hwnd) {
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        using DwmSetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        DwmSetAttrFn fn = nullptr;
        FARPROC raw = GetProcAddress(dwm, "DwmSetWindowAttribute");
        std::memcpy(&fn, &raw, sizeof(fn));
        if (fn) {
            BOOL dark = TRUE;
            fn(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
            fn(hwnd, 19 /* legacy dark mode attr */, &dark, sizeof(dark));
            COLORREF cap = COL_SIDEBAR;
            fn(hwnd, 35 /* DWMWA_CAPTION_COLOR */, &cap, sizeof(cap));
            COLORREF bdr = COL_CARD_BDR;
            fn(hwnd, 34 /* DWMWA_BORDER_COLOR */, &bdr, sizeof(bdr));
        }
        FreeLibrary(dwm);
    }
}

static void apply_dark_control_theme(HWND ctrl, const wchar_t* theme_name) {
    if (HMODULE ux = LoadLibraryW(L"uxtheme.dll")) {
        using SetThemeFn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
        SetThemeFn fn = nullptr;
        FARPROC raw = GetProcAddress(ux, "SetWindowTheme");
        std::memcpy(&fn, &raw, sizeof(fn));
        if (fn) {
            fn(ctrl, theme_name, nullptr);
        }
        FreeLibrary(ux);
    }
}

static void draw_round_box(HDC hdc, RECT rc, int rad, COLORREF fill, COLORREF border, int border_w = 1) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, border_w, border);
    HGDIOBJ old_br = SelectObject(hdc, br);
    HGDIOBJ old_pen = SelectObject(hdc, pen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, rad, rad);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(br);
    DeleteObject(pen);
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
    wc.hbrBackground = nullptr;
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101));
    wc.lpszClassName = kSettingsClass;
    RegisterClassW(&wc);

    const float scale = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    const int win_w = static_cast<int>(std::lround(860.0f * scale));
    const int win_h = static_cast<int>(std::lround(616.0f * scale));

    hwnd_ = CreateWindowExW(
        0,
        kSettingsClass,
        L"Volume 3  |  Web3 Native Edition",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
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
        apply_dark_window_chrome(hwnd_);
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
            self->br_bg_ = CreateSolidBrush(COL_BG);
            self->br_sidebar_ = CreateSolidBrush(COL_SIDEBAR);
            self->br_card_ = CreateSolidBrush(COL_CARD);
            self->br_input_ = CreateSolidBrush(COL_INPUT);
            self->build_controls(hwnd);
            self->switch_tab(0);
            self->populate_controls();
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            self->paint_backdrop(hdc, rc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            HWND ctrl = reinterpret_cast<HWND>(lp);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, COL_TEXT);
            bool in_card = false;
            for (const auto& tc : self->ctrls_) {
                if (tc.hwnd == ctrl) {
                    in_card = tc.in_card;
                    break;
                }
            }
            if (ctrl == GetDlgItem(hwnd, ID_Q_STATUS_LBL) || ctrl == GetDlgItem(hwnd, ID_A_MEM_LBL)) {
                SetTextColor(dc, COL_MUTED);
            }
            SetBkColor(dc, in_card ? COL_CARD : COL_BG);
            return reinterpret_cast<LRESULT>(in_card ? self->br_card_ : self->br_bg_);
        }

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetTextColor(dc, COL_TEXT);
            SetBkColor(dc, COL_INPUT);
            return reinterpret_cast<LRESULT>(self->br_input_);
        }

        case WM_DRAWITEM:
            if (lp) self->handle_draw_item(reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
            return TRUE;

        case WM_NOTIFY:
            if (lp) {
                auto* nm = reinterpret_cast<NMHDR*>(lp);
                if (nm->code == NM_CUSTOMDRAW) {
                    return self->handle_custom_draw(nm);
                }
            }
            return 0;

        case WM_COMMAND:
            self->handle_command(wp, lp);
            return 0;

        case WM_HSCROLL:
            if (lp) self->handle_hscroll(reinterpret_cast<HWND>(lp), lp);
            return 0;

        case WM_MOUSEWHEEL:
            if (self->current_tab_ == 3 && self->gallery_scroll_hwnd_) {
                SendMessageW(self->gallery_scroll_hwnd_, WM_MOUSEWHEEL, wp, lp);
                return 0;
            }
            break;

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
            InvalidateRect(GetDlgItem(hwnd, ID_HDR_MUTE_BTN), nullptr, FALSE);
            if (self->current_tab_ == 4) {
                if (HWND sl = GetDlgItem(hwnd, ID_M_MASTER_SLIDER)) SendMessageW(sl, TBM_SETPOS, TRUE, pct);
                SetDlgItemTextW(hwnd, ID_M_MASTER_LBL, buf);
                SetDlgItemTextW(hwnd, ID_M_MASTER_MUTE, muted ? L"Unmute" : L"Mute");
                InvalidateRect(GetDlgItem(hwnd, ID_M_MASTER_MUTE), nullptr, FALSE);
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
            if (self->font_small_) DeleteObject(self->font_small_);
            if (self->br_bg_) DeleteObject(self->br_bg_);
            if (self->br_sidebar_) DeleteObject(self->br_sidebar_);
            if (self->br_card_) DeleteObject(self->br_card_);
            if (self->br_input_) DeleteObject(self->br_input_);
            self->font_normal_ = self->font_bold_ = self->font_title_ = self->font_small_ = nullptr;
            self->br_bg_ = self->br_sidebar_ = self->br_card_ = self->br_input_ = nullptr;
            self->ctrls_.clear();
            self->cards_.clear();
            self->gallery_scroll_hwnd_ = nullptr;
            self->hwnd_ = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void SettingsWindow::paint_backdrop(HDC hdc, const RECT& client_rc) {
    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    auto px = [sc](int v) { return static_cast<int>(std::lround(v * sc)); };

    const int w = client_rc.right - client_rc.left;
    const int h = client_rc.bottom - client_rc.top;
    if (w <= 0 || h <= 0) return;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);

    // Main dark obsidian canvas
    FillRect(mem, &client_rc, br_bg_);

    // Left sidebar backdrop
    const int side_w = px(200);
    RECT side_rc{0, 0, side_w, h};
    FillRect(mem, &side_rc, br_sidebar_);

    // Subtle vertical divider line + cyber glow header accent
    HPEN div_pen = CreatePen(PS_SOLID, 1, COL_CARD_BDR);
    HGDIOBJ old_pen = SelectObject(mem, div_pen);
    MoveToEx(mem, side_w, 0, nullptr);
    LineTo(mem, side_w, h);
    SelectObject(mem, old_pen);
    DeleteObject(div_pen);

    // Web3 brand block on top-left sidebar
    RECT badge_rc{px(16), px(16), px(44), px(44)};
    draw_round_box(mem, badge_rc, px(8), RGB(14, 116, 144), COL_ACCENT, 1);
    SetBkMode(mem, TRANSPARENT);
    SelectObject(mem, font_bold_);
    SetTextColor(mem, COL_TEXT);
    DrawTextW(mem, L"V3", -1, &badge_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT title_rc{px(54), px(14), px(190), px(34)};
    SelectObject(mem, font_title_);
    SetTextColor(mem, COL_TEXT);
    DrawTextW(mem, L"VOLUME 3", -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT sub_rc{px(54), px(33), px(190), px(48)};
    SelectObject(mem, font_small_);
    SetTextColor(mem, COL_ACCENT);
    DrawTextW(mem, L"WEB3 NATIVE HUD", -1, &sub_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Live hook status pill on sidebar
    const bool panicked = cbs_.on_is_panic ? cbs_.on_is_panic() : false;
    RECT stat_pill{px(16), px(58), px(184), px(80)};
    draw_round_box(
        mem,
        stat_pill,
        px(10),
        panicked ? RGB(69, 10, 10) : RGB(6, 78, 59),
        panicked ? COL_DANGER : RGB(16, 185, 129),
        1
    );
    SelectObject(mem, font_small_);
    SetTextColor(mem, panicked ? RGB(254, 202, 202) : RGB(167, 243, 208));
    DrawTextW(mem, panicked ? L"PAUSED  |  PANIC STOP" : L"ONLINE  |  HOOK ACTIVE", -1, &stat_pill, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // Bottom sidebar badge
    RECT ver_rc{px(16), h - px(48), px(184), h - px(14)};
    draw_round_box(mem, ver_rc, px(10), COL_CARD, COL_CARD_BDR, 1);
    RECT ver_t1{px(24), h - px(44), px(176), h - px(29)};
    RECT ver_t2{px(24), h - px(29), px(176), h - px(16)};
    SetTextColor(mem, COL_TEXT);
    DrawTextW(mem, L"Pure C++20 Win32 Engine", -1, &ver_t1, DT_LEFT | DT_SINGLELINE);
    SetTextColor(mem, COL_MUTED);
    DrawTextW(mem, L"Zero WebView2 · Ultra-Light", -1, &ver_t2, DT_LEFT | DT_SINGLELINE);

    // Render active cards (-1 header + current_tab_)
    for (const auto& card : cards_) {
        if (card.tab != -1 && card.tab != current_tab_) continue;
        RECT crc{px(card.x), px(card.y), px(card.x + card.w), px(card.y + card.h)};
        draw_round_box(mem, crc, px(12), COL_CARD, COL_CARD_BDR, 1);
        if (card.title && *card.title) {
            RECT trc{px(card.x + 14), px(card.y + 8), px(card.x + card.w - 14), px(card.y + 28)};
            SelectObject(mem, font_bold_);
            SetTextColor(mem, COL_ACCENT);
            DrawTextW(mem, card.title, -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

void SettingsWindow::handle_draw_item(const DRAWITEMSTRUCT* dis) {
    if (!dis || !dis->hwndItem) return;
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    const CtrlKind kind = get_ctrl_kind(dis->hwndItem);
    const LONG_PTR data = get_ctrl_data(dis->hwndItem);
    const int id = static_cast<int>(dis->CtlID);

    // Gallery card renders live GDI+ OSD preview directly
    if (kind == KIND_GALLERY_CARD) {
        const int theme_idx = id - ID_G_CARD_0;
        if (theme_idx >= 0 && theme_idx < kOsdThemeCount && settings_) {
            OsdDisplayParams dp;
            dp.config = settings_->osd;
            dp.config.theme = static_cast<OsdTheme>(theme_idx);
            dp.config.show_percentage = true;
            dp.config.show_target = true;
            dp.volume = gallery_preview_vol_;
            dp.muted = gallery_preview_muted_;
            dp.target_label = "Master Volume";
            const bool selected = (static_cast<int>(settings_->osd.theme) == theme_idx);
            const bool hovered = (dis->itemState & ODS_SELECTED) != 0;
            OsdWindow::paint_preview_card(hdc, w, h, dp, selected, hovered);
        }
        return;
    }

    wchar_t text[256] = {};
    GetWindowTextW(dis->hwndItem, text, 256);

    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    auto px = [sc](int v) { return static_cast<int>(std::lround(v * sc)); };
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);

    RECT local{0, 0, w, h};
    SetBkMode(mem, TRANSPARENT);
    SelectObject(mem, font_bold_);

    if (kind == KIND_NAV_BTN) {
        FillRect(mem, &local, br_sidebar_);
        const int nav_idx = id - ID_NAV_QUICK;
        const bool active = (nav_idx == current_tab_);
        if (active || pressed) {
            draw_round_box(mem, local, px(10), RGB(21, 31, 52), active ? COL_ACCENT : COL_INDIGO, 1);
            RECT bar{px(3), px(7), px(7), h - px(7)};
            draw_round_box(mem, bar, px(3), COL_ACCENT, COL_ACCENT, 1);
        } else {
            draw_round_box(mem, local, px(10), COL_SIDEBAR, COL_SIDEBAR, 1);
        }
        RECT tr{px(16), 0, w - px(8), h};
        SetTextColor(mem, active ? COL_TEXT : COL_MUTED);
        DrawTextW(mem, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (kind == KIND_TOGGLE) {
        FillRect(mem, &local, br_card_);
        const bool on = (data != 0);
        const int sw_w = px(36);
        const int sw_h = px(20);
        const int sw_y = (h - sw_h) / 2;
        RECT track{px(2), sw_y, px(2) + sw_w, sw_y + sw_h};
        draw_round_box(mem, track, sw_h, on ? RGB(14, 116, 144) : RGB(30, 41, 59), on ? COL_ACCENT : COL_CARD_BDR, 1);
        const int knob_d = px(14);
        const int kx = on ? (track.right - knob_d - px(3)) : (track.left + px(3));
        const int ky = sw_y + (sw_h - knob_d) / 2;
        RECT knob{kx, ky, kx + knob_d, ky + knob_d};
        draw_round_box(mem, knob, knob_d, on ? COL_ACCENT : COL_MUTED, on ? COL_TEXT : COL_MUTED, 1);
        RECT tr{track.right + px(10), 0, w, h};
        SelectObject(mem, font_normal_);
        SetTextColor(mem, on ? COL_TEXT : COL_MUTED);
        DrawTextW(mem, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else if (kind == KIND_RADIO) {
        FillRect(mem, &local, br_card_);
        const bool on = (data != 0);
        draw_round_box(mem, local, px(8), on ? RGB(20, 44, 72) : COL_INPUT, on ? COL_ACCENT : COL_CARD_BDR, 1);
        SetTextColor(mem, on ? COL_TEXT : COL_MUTED);
        DrawTextW(mem, text, -1, &local, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (kind == KIND_ACCENT_BTN) {
        FillRect(mem, &local, br_card_);
        const COLORREF sw = static_cast<COLORREF>(data);
        const uint32_t btn_rgb = ((GetRValue(sw) & 0xFFu) << 16) | ((GetGValue(sw) & 0xFFu) << 8) | (GetBValue(sw) & 0xFFu);
        const bool active = settings_ && (settings_->osd.accent_rgb == btn_rgb);
        draw_round_box(mem, local, px(8), pressed ? COL_BTN_HOV : COL_INPUT, active ? sw : COL_CARD_BDR, active ? 2 : 1);
        const int d = px(10);
        RECT dot{px(8), (h - d) / 2, px(8) + d, (h + d) / 2};
        draw_round_box(mem, dot, d, sw, sw, 1);
        RECT tr{dot.right + px(6), 0, w - px(4), h};
        SelectObject(mem, font_small_);
        SetTextColor(mem, active ? COL_TEXT : COL_MUTED);
        DrawTextW(mem, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        // Check whether this button sits inside a card to match corners seamlessly
        bool in_card = false;
        for (const auto& tc : ctrls_) {
            if (tc.hwnd == dis->hwndItem) {
                in_card = tc.in_card;
                break;
            }
        }
        FillRect(mem, &local, in_card ? br_card_ : br_bg_);
        const bool active = (data != 0);
        COLORREF fill = COL_BTN;
        COLORREF bdr = active ? COL_ACCENT : COL_CARD_BDR;
        COLORREF fg = COL_TEXT;
        if (kind == KIND_PRIMARY_BTN) {
            fill = pressed ? RGB(2, 132, 199) : COL_ACCENT;
            bdr = RGB(125, 211, 252);
            fg = COL_DARK_TXT;
        } else if (kind == KIND_DANGER_BTN) {
            fill = pressed ? RGB(153, 27, 27) : RGB(88, 22, 34);
            bdr = COL_DANGER;
            fg = RGB(254, 202, 202);
        } else if (active) {
            fill = RGB(20, 44, 72);
        } else if (pressed) {
            fill = COL_BTN_HOV;
        }
        draw_round_box(mem, local, px(9), fill, bdr, active ? 2 : 1);
        SetTextColor(mem, fg);
        DrawTextW(mem, text, -1, &local, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

LRESULT SettingsWindow::handle_custom_draw(NMHDR* nm) {
    auto* cd = reinterpret_cast<NMCUSTOMDRAW*>(nm);
    if (cd->dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;
    }
    if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
        if (cd->dwItemSpec == TBCD_CHANNEL) {
            RECT r = cd->rc;
            draw_round_box(cd->hdc, r, 6, RGB(30, 41, 59), COL_CARD_BDR, 1);
            const LONG_PTR pos = SendMessageW(nm->hwndFrom, TBM_GETPOS, 0, 0);
            const LONG_PTR mn = SendMessageW(nm->hwndFrom, TBM_GETRANGEMIN, 0, 0);
            const LONG_PTR mx = SendMessageW(nm->hwndFrom, TBM_GETRANGEMAX, 0, 0);
            if (mx > mn) {
                const float ratio = std::clamp(static_cast<float>(pos - mn) / static_cast<float>(mx - mn), 0.0f, 1.0f);
                RECT fill = r;
                fill.right = fill.left + static_cast<LONG>((r.right - r.left) * ratio);
                if (fill.right > fill.left + 2) {
                    draw_round_box(cd->hdc, fill, 6, COL_ACCENT, COL_ACCENT, 1);
                }
            }
            return CDRF_SKIPDEFAULT;
        }
        if (cd->dwItemSpec == TBCD_THUMB) {
            RECT r = cd->rc;
            draw_round_box(cd->hdc, r, 8, COL_ACCENT, COL_TEXT, 1);
            return CDRF_SKIPDEFAULT;
        }
        if (cd->dwItemSpec == TBCD_TICS) {
            return CDRF_SKIPDEFAULT;
        }
    }
    return CDRF_DODEFAULT;
}

void SettingsWindow::build_controls(HWND hwnd) {
    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    auto px = [sc](int v) { return static_cast<int>(std::lround(v * sc)); };

    font_normal_ = CreateFontW(px(-13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_bold_ = CreateFontW(px(-13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_title_ = CreateFontW(px(-15), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    font_small_ = CreateFontW(px(-11), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    auto add_ctrl = [&](int tab, bool in_card, const wchar_t* cls, const wchar_t* txt, DWORD style,
                        int x, int y, int w, int h, int id, CtrlKind kind = KIND_NONE, LONG_PTR meta = 0, HFONT f = nullptr) -> HWND {
        HWND c = CreateWindowExW(
            0, cls, txt, WS_CHILD | WS_VISIBLE | style,
            px(x), px(y), px(w), px(h), hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
            GetModuleHandleW(nullptr), nullptr
        );
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : font_normal_), TRUE);
        if (kind != KIND_NONE) set_ctrl_meta(c, kind, meta);
        ctrls_.push_back({c, tab, in_card});
        return c;
    };

    auto add_btn = [&](int tab, bool in_card, const wchar_t* txt, int x, int y, int w, int h, int id, CtrlKind kind = KIND_PILL_BTN, LONG_PTR meta = 0) -> HWND {
        return add_ctrl(tab, in_card, WC_BUTTONW, txt, BS_OWNERDRAW, x, y, w, h, id, kind, meta, font_bold_);
    };

    auto add_toggle = [&](int tab, bool in_card, const wchar_t* txt, int x, int y, int w, int h, int id) -> HWND {
        return add_ctrl(tab, in_card, WC_BUTTONW, txt, BS_OWNERDRAW, x, y, w, h, id, KIND_TOGGLE, 0, font_normal_);
    };

    auto add_radio = [&](int tab, bool in_card, const wchar_t* txt, int x, int y, int w, int h, int id) -> HWND {
        return add_ctrl(tab, in_card, WC_BUTTONW, txt, BS_OWNERDRAW, x, y, w, h, id, KIND_RADIO, 0, font_bold_);
    };

    auto add_edit = [&](int tab, bool in_card, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id) -> HWND {
        HWND c = CreateWindowExW(0, WC_EDITW, txt, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | style,
                                 px(x), px(y), px(w), px(h), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_normal_), TRUE);
        ctrls_.push_back({c, tab, in_card});
        return c;
    };

    auto add_combo = [&](int tab, bool in_card, int x, int y, int w, int h, int id) -> HWND {
        HWND c = add_ctrl(tab, in_card, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, x, y, w, h, id);
        apply_dark_control_theme(c, L"DarkMode_CFD");
        return c;
    };

    auto add_slider = [&](int tab, bool in_card, int x, int y, int w, int h, int id, int min_v, int max_v) -> HWND {
        HWND c = add_ctrl(tab, in_card, TRACKBAR_CLASSW, L"", TBS_HORZ | TBS_NOTICKS, x, y, w, h, id);
        SendMessageW(c, TBM_SETRANGE, TRUE, MAKELPARAM(min_v, max_v));
        return c;
    };

    auto add_card = [&](int tab, int x, int y, int w, int h, const wchar_t* title = nullptr) {
        cards_.push_back({tab, x, y, w, h, title});
    };

    // ==================== LEFT SIDEBAR NAVIGATION (-1) ====================
    const wchar_t* nav_names[kNavTabCount] = {
        L"  Quick Setup",
        L"  Scroll Areas",
        L"  Volume Popup",
        L"  OSD Gallery",
        L"  Audio Mixer",
        L"  Advanced",
    };
    for (int i = 0; i < kNavTabCount; ++i) {
        add_btn(-1, false, nav_names[i], 14, 96 + i * 42, 172, 36, ID_NAV_QUICK + i, KIND_NAV_BTN);
    }

    // ==================== TOP HEADER CARD (-1) ====================
    add_card(-1, 214, 12, 616, 46, nullptr);
    add_ctrl(-1, true, WC_STATICW, L"Master Sound", 0, 228, 25, 92, 20, 0, KIND_NONE, 0, font_bold_);
    add_btn(-1, true, L"Mute", 326, 20, 74, 30, ID_HDR_MUTE_BTN, KIND_PILL_BTN);
    add_slider(-1, true, 410, 22, 206, 26, ID_HDR_VOL_SLIDER, 0, 100);
    add_ctrl(-1, true, WC_STATICW, L"50%", 0, 622, 25, 48, 20, ID_HDR_VOL_LBL, KIND_NONE, 0, font_bold_);
    add_btn(-1, true, L"Show Popup", 682, 20, 134, 30, ID_HDR_PREVIEW_BTN, KIND_PRIMARY_BTN);

    // ==================== TAB 0: QUICK SETUP ====================
    add_card(0, 214, 70, 616, 152, L"1. Choose Screen Edge For Scroll Volume");
    add_btn(0, true, L"Windows Taskbar (Bottom)", 230, 108, 284, 44, ID_Q_EDGE_BOTTOM);
    add_btn(0, true, L"Top Screen Edge", 528, 108, 284, 44, ID_Q_EDGE_TOP);
    add_btn(0, true, L"Left Screen Edge", 230, 162, 284, 44, ID_Q_EDGE_LEFT);
    add_btn(0, true, L"Right Screen Edge", 528, 162, 284, 44, ID_Q_EDGE_RIGHT);

    add_card(0, 214, 236, 616, 186, L"2. Everyday Controls");
    add_toggle(0, true, L"Enable Scroll Volume Control Everywhere", 232, 272, 460, 28, ID_Q_ENABLE_ZONES);
    add_toggle(0, true, L"Show Highlight Area on Screen (Click-Through Overlay)", 232, 306, 520, 28, ID_Q_SHOW_HIGHLIGHT);
    add_toggle(0, true, L"Start Automatically With Windows", 232, 340, 460, 28, ID_Q_AUTOSTART);
    add_toggle(0, true, L"Show Volume Popup (OSD) When Scrolling", 232, 374, 460, 28, ID_Q_SHOW_OSD);

    add_card(0, 214, 436, 616, 126, L"Quick Tips & Shortcuts");
    add_ctrl(0, true, WC_STATICW,
        L"Move your mouse over the selected taskbar/screen edge and spin the wheel to adjust volume.\n"
        L"Check the 'OSD Gallery' page on the left to scroll and preview all 24 popup themes live on one page!\n"
        L"Hotkeys: Ctrl+Alt+V toggles area highlights  |  Ctrl+Alt+Shift+Esc emergency-stops mouse hooks.",
        0, 230, 470, 584, 78, ID_Q_STATUS_LBL);

    // ==================== TAB 1: SCROLL AREAS ====================
    add_card(1, 214, 70, 616, 148, L"Area Selection & Screen Position");
    add_combo(1, true, 230, 102, 320, 200, ID_Z_SELECT_COMBO);
    add_btn(1, true, L"+ New Area", 560, 101, 122, 26, ID_Z_ADD_BTN, KIND_PRIMARY_BTN);
    add_btn(1, true, L"Delete Area", 692, 101, 122, 26, ID_Z_DEL_BTN, KIND_DANGER_BTN);

    add_ctrl(1, true, WC_STATICW, L"Name:", 0, 230, 140, 48, 20, 0);
    add_edit(1, true, L"", 0, 282, 137, 200, 24, ID_Z_NAME_EDIT);
    add_toggle(1, true, L"Active", 494, 136, 118, 26, ID_Z_ENABLE_CHK);
    add_toggle(1, true, L"Show Highlight", 624, 136, 190, 26, ID_Z_SHOW_HIGHLIGHT);

    add_ctrl(1, true, WC_STATICW, L"Screen Edge:", 0, 230, 178, 95, 20, 0, KIND_NONE, 0, font_bold_);
    add_radio(1, true, L"Taskbar (Bottom)", 332, 174, 136, 26, ID_Z_EDGE_BOTTOM);
    add_radio(1, true, L"Top", 476, 174, 82, 26, ID_Z_EDGE_TOP);
    add_radio(1, true, L"Left", 566, 174, 82, 26, ID_Z_EDGE_LEFT);
    add_radio(1, true, L"Right", 656, 174, 82, 26, ID_Z_EDGE_RIGHT);

    add_card(1, 214, 230, 616, 166, L"Exact Height & Width (px)");
    add_ctrl(1, true, WC_STATICW, L"Height (px):", 0, 230, 266, 86, 20, 0, KIND_NONE, 0, font_bold_);
    add_slider(1, true, 320, 262, 340, 26, ID_Z_HEIGHT_SLIDER, 16, 1080);
    add_edit(1, true, L"48", ES_NUMBER, 668, 264, 62, 23, ID_Z_HEIGHT_EDIT);
    add_btn(1, true, L"Apply", 738, 263, 76, 25, ID_Z_HEIGHT_APPLY);
    add_btn(1, true, L"Taskbar Auto", 320, 294, 108, 23, ID_Z_CHIP_H_TB);
    add_btn(1, true, L"Slim (36px)", 434, 294, 98, 23, ID_Z_CHIP_H_36);
    add_btn(1, true, L"Half (50%)", 538, 294, 98, 23, ID_Z_CHIP_H_HALF);
    add_btn(1, true, L"Full Height", 642, 294, 98, 23, ID_Z_CHIP_H_FULL);

    add_ctrl(1, true, WC_STATICW, L"Width (px):", 0, 230, 330, 86, 20, 0, KIND_NONE, 0, font_bold_);
    add_slider(1, true, 320, 326, 340, 26, ID_Z_WIDTH_SLIDER, 16, 1920);
    add_edit(1, true, L"1920", ES_NUMBER, 668, 328, 62, 23, ID_Z_WIDTH_EDIT);
    add_btn(1, true, L"Apply", 738, 327, 76, 25, ID_Z_WIDTH_APPLY);
    add_btn(1, true, L"Slim (36px)", 320, 358, 98, 23, ID_Z_CHIP_W_36);
    add_btn(1, true, L"Medium (80px)", 424, 358, 114, 23, ID_Z_CHIP_W_80);
    add_btn(1, true, L"Half (50%)", 544, 358, 98, 23, ID_Z_CHIP_W_HALF);
    add_btn(1, true, L"Full Width", 648, 358, 98, 23, ID_Z_CHIP_W_FULL);

    add_card(1, 214, 408, 616, 154, L"Audio Target & Wheel Action");
    add_ctrl(1, true, WC_STATICW, L"Sound Target:", 0, 230, 444, 100, 20, 0, KIND_NONE, 0, font_bold_);
    add_combo(1, true, 336, 441, 224, 160, ID_Z_TARGET_COMBO);
    add_combo(1, true, 570, 441, 244, 180, ID_Z_APP_COMBO);

    add_ctrl(1, true, WC_STATICW, L"Scroll Step:", 0, 230, 480, 90, 20, 0, KIND_NONE, 0, font_bold_);
    add_slider(1, true, 336, 476, 310, 26, ID_Z_STEP_SLIDER, 1, 15);
    add_ctrl(1, true, WC_STATICW, L"2%", 0, 656, 480, 50, 20, ID_Z_STEP_LBL, KIND_NONE, 0, font_bold_);

    add_toggle(1, true, L"Middle-Click Wheel to Mute / Unmute", 230, 518, 286, 28, ID_Z_MID_MUTE);
    add_toggle(1, true, L"Invert Scroll Direction", 530, 518, 240, 28, ID_Z_INVERT);

    // ==================== TAB 2: VOLUME POPUP (OSD) ====================
    add_card(2, 214, 70, 616, 268, L"Popup Theme, Position & Neon Accent");
    add_toggle(2, true, L"Enable On-Screen Volume Popup (OSD)", 230, 106, 350, 28, ID_O_ENABLE);
    add_btn(2, true, L"Show Popup Now", 648, 105, 166, 30, ID_O_TEST_BTN, KIND_PRIMARY_BTN);

    add_ctrl(2, true, WC_STATICW, L"Popup Theme:", 0, 230, 152, 130, 20, 0, KIND_NONE, 0, font_bold_);
    add_combo(2, true, 370, 148, 290, 260, ID_O_THEME_COMBO);

    add_ctrl(2, true, WC_STATICW, L"Screen Position:", 0, 230, 192, 130, 20, 0, KIND_NONE, 0, font_bold_);
    add_combo(2, true, 370, 188, 290, 240, ID_O_POS_COMBO);

    add_ctrl(2, true, WC_STATICW, L"Accent Color:", 0, 230, 234, 130, 20, 0, KIND_NONE, 0, font_bold_);
    add_btn(2, true, L"Cyan",   370, 229, 72, 28, ID_O_ACCENT_BLUE,   KIND_ACCENT_BTN, static_cast<LONG_PTR>(RGB(56, 189, 248)));
    add_btn(2, true, L"Indigo", 448, 229, 76, 28, ID_O_ACCENT_INDIGO, KIND_ACCENT_BTN, static_cast<LONG_PTR>(RGB(129, 140, 248)));
    add_btn(2, true, L"Emerald",530, 229, 82, 28, ID_O_ACCENT_GREEN,  KIND_ACCENT_BTN, static_cast<LONG_PTR>(RGB(16, 185, 129)));
    add_btn(2, true, L"Rose",   618, 229, 68, 28, ID_O_ACCENT_ROSE,   KIND_ACCENT_BTN, static_cast<LONG_PTR>(RGB(244, 63, 94)));
    add_btn(2, true, L"Amber",  692, 229, 72, 28, ID_O_ACCENT_AMBER,  KIND_ACCENT_BTN, static_cast<LONG_PTR>(RGB(245, 158, 11)));
    add_btn(2, true, L"Violet", 370, 264, 78, 28, ID_O_ACCENT_PURPLE, KIND_ACCENT_BTN, static_cast<LONG_PTR>(RGB(139, 92, 246)));

    add_card(2, 214, 352, 616, 210, L"Timing & Display Details");
    add_ctrl(2, true, WC_STATICW, L"Stay Visible Time:", 0, 230, 392, 130, 20, 0, KIND_NONE, 0, font_bold_);
    add_slider(2, true, 370, 388, 310, 26, ID_O_DUR_SLIDER, 400, 4000);
    add_ctrl(2, true, WC_STATICW, L"1.2 sec", 0, 690, 392, 90, 20, ID_O_DUR_LBL, KIND_NONE, 0, font_bold_);

    add_toggle(2, true, L"Hide Popup During Fullscreen Apps / Games", 230, 434, 420, 28, ID_O_FS_HIDE_CHK);
    add_toggle(2, true, L"Show Target Name in Popup (e.g. Chrome / Master)", 230, 468, 440, 28, ID_O_TARGET_CHK);
    add_toggle(2, true, L"Show Percentage Readout (%) in Popup", 230, 502, 420, 28, ID_O_PCT_CHK);

    // ==================== TAB 3: OSD GALLERY (ONE SCROLLABLE PAGE) ====================
    add_card(3, 214, 70, 616, 54, nullptr);
    add_ctrl(3, true, WC_STATICW, L"Preview:", 0, 226, 87, 56, 20, 0, KIND_NONE, 0, font_bold_);
    add_slider(3, true, 284, 84, 158, 24, ID_G_VOL_SLIDER, 0, 100);
    add_ctrl(3, true, WC_STATICW, L"68%", 0, 448, 87, 38, 20, ID_G_VOL_LBL, KIND_NONE, 0, font_bold_);
    add_btn(3, true, L"Mute", 490, 83, 72, 27, ID_G_MUTE_BTN);
    add_btn(3, true, L"Pop Live", 570, 83, 96, 27, ID_G_POP_BTN, KIND_PRIMARY_BTN);
    add_ctrl(3, true, WC_STATICW, L"All 24 Themes (Scroll)", 0, 678, 87, 144, 20, ID_G_INFO_LBL, KIND_NONE, 0, font_bold_);

    WNDCLASSW gwc{};
    gwc.lpfnWndProc = SettingsWindow::gallery_wnd_proc;
    gwc.hInstance = GetModuleHandleW(nullptr);
    gwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    gwc.lpszClassName = kGalleryScrollClass;
    RegisterClassW(&gwc);

    const int gv_x = 214;
    const int gv_y = 134;
    const int gv_w = 616;
    const int gv_h = 434;
    gallery_scroll_y_ = 0;
    gallery_view_h_ = px(gv_h);
    gallery_scroll_hwnd_ = CreateWindowExW(
        0,
        kGalleryScrollClass,
        L"",
        WS_CHILD | WS_VSCROLL | WS_CLIPCHILDREN,
        px(gv_x), px(gv_y), px(gv_w), px(gv_h),
        hwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );
    apply_dark_control_theme(gallery_scroll_hwnd_, L"DarkMode_Explorer");

    const int rows = (kOsdThemeCount + 2) / 3;
    gallery_content_h_ = px(rows * 142 + 6);
    for (int i = 0; i < kOsdThemeCount; ++i) {
        const int col = i % 3;
        const int row = i / 3;
        const int gx = col * 200;
        const int gy = row * 142;
        HWND card = CreateWindowExW(
            0, WC_BUTTONW, L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            px(gx), px(gy), px(190), px(132), gallery_scroll_hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_G_CARD_0 + i)),
            GetModuleHandleW(nullptr), nullptr
        );
        set_ctrl_meta(card, KIND_GALLERY_CARD, i);
    }

    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = std::max(0, gallery_content_h_ - 1);
    si.nPage = static_cast<UINT>(std::max(1, gallery_view_h_));
    si.nPos = 0;
    SetScrollInfo(gallery_scroll_hwnd_, SB_VERT, &si, TRUE);

    // ==================== TAB 4: AUDIO MIXER ====================
    add_card(4, 214, 70, 616, 152, L"System Endpoints");
    add_btn(4, true, L"Refresh Running Apps", 652, 76, 162, 26, ID_M_REFRESH_BTN);

    add_ctrl(4, true, WC_STATICW, L"Main Speakers:", 0, 230, 124, 110, 20, 0, KIND_NONE, 0, font_bold_);
    add_btn(4, true, L"Mute", 346, 119, 82, 28, ID_M_MASTER_MUTE);
    add_slider(4, true, 438, 121, 310, 26, ID_M_MASTER_SLIDER, 0, 100);
    add_ctrl(4, true, WC_STATICW, L"50%", 0, 756, 124, 54, 20, ID_M_MASTER_LBL, KIND_NONE, 0, font_bold_);

    add_ctrl(4, true, WC_STATICW, L"Microphone:", 0, 230, 170, 110, 20, 0, KIND_NONE, 0, font_bold_);
    add_btn(4, true, L"Mute", 346, 165, 82, 28, ID_M_MIC_MUTE);
    add_slider(4, true, 438, 167, 310, 26, ID_M_MIC_SLIDER, 0, 100);
    add_ctrl(4, true, WC_STATICW, L"100%", 0, 756, 170, 54, 20, ID_M_MIC_LBL, KIND_NONE, 0, font_bold_);

    add_card(4, 214, 236, 616, 170, L"Per-App Session Mixer");
    add_combo(4, true, 230, 276, 340, 220, ID_M_APP_COMBO);
    add_btn(4, true, L"Assign App to Scroll Area", 584, 274, 228, 28, ID_M_APP_ASSIGN, KIND_PRIMARY_BTN);
    add_btn(4, true, L"Mute App", 230, 326, 106, 28, ID_M_APP_MUTE);
    add_slider(4, true, 348, 328, 400, 26, ID_M_APP_SLIDER, 0, 100);
    add_ctrl(4, true, WC_STATICW, L"100%", 0, 756, 331, 54, 20, ID_M_APP_LBL, KIND_NONE, 0, font_bold_);

    // ==================== TAB 5: ADVANCED ====================
    add_card(5, 214, 70, 616, 126, L"Volume Safety Limits & Fast Scroll");
    add_ctrl(5, true, WC_STATICW, L"Min Vol:", 0, 230, 110, 62, 20, 0);
    add_slider(5, true, 296, 106, 165, 24, ID_A_MIN_SLIDER, 0, 100);
    add_ctrl(5, true, WC_STATICW, L"0%", 0, 468, 110, 46, 20, ID_A_MIN_LBL, KIND_NONE, 0, font_bold_);
    add_ctrl(5, true, WC_STATICW, L"Max Vol:", 0, 524, 110, 62, 20, 0);
    add_slider(5, true, 592, 106, 165, 24, ID_A_MAX_SLIDER, 0, 100);
    add_ctrl(5, true, WC_STATICW, L"100%", 0, 764, 110, 48, 20, ID_A_MAX_LBL, KIND_NONE, 0, font_bold_);

    add_ctrl(5, true, WC_STATICW, L"Jump Cap:", 0, 230, 152, 75, 20, 0);
    add_combo(5, true, 310, 148, 175, 160, ID_A_SOFT_COMBO);
    add_toggle(5, true, L"Fast Scroll Boost (Speed Acceleration)", 506, 148, 300, 28, ID_A_ACCEL_CHK);

    add_card(5, 214, 210, 616, 126, L"Night Quiet Mode");
    add_toggle(5, true, L"Enable Night Volume Cap", 230, 246, 224, 28, ID_A_NIGHT_CHK);
    add_ctrl(5, true, WC_STATICW, L"Start Hr:", 0, 468, 250, 56, 20, 0);
    add_edit(5, true, L"22", ES_NUMBER, 528, 247, 44, 23, ID_A_NIGHT_START);
    add_ctrl(5, true, WC_STATICW, L"End Hr:", 0, 586, 250, 52, 20, 0);
    add_edit(5, true, L"7", ES_NUMBER, 642, 247, 44, 23, ID_A_NIGHT_END);
    add_btn(5, true, L"Apply", 698, 246, 94, 25, ID_A_NIGHT_APPLY);

    add_ctrl(5, true, WC_STATICW, L"Night Cap Limit:", 0, 230, 294, 110, 20, 0);
    add_slider(5, true, 348, 290, 280, 24, ID_A_NIGHT_CAP_SLIDER, 5, 100);
    add_ctrl(5, true, WC_STATICW, L"30%", 0, 636, 294, 60, 20, ID_A_NIGHT_CAP_LBL, KIND_NONE, 0, font_bold_);

    add_card(5, 214, 350, 616, 212, L"Fullscreen Guard, System & Telemetry");
    add_toggle(5, true, L"Pause Scroll Areas During Fullscreen Games / Videos", 230, 386, 480, 28, ID_A_FS_PAUSE_CHK);
    add_btn(5, true, L"Open Config Folder", 230, 434, 178, 32, ID_A_OPEN_LOGS_BTN);
    add_btn(5, true, L"Emergency Stop Hooks", 422, 434, 198, 32, ID_A_PANIC_BTN, KIND_DANGER_BTN);
    add_btn(5, true, L"Reset Defaults", 634, 434, 178, 32, ID_A_RESET_BTN);
    add_ctrl(5, true, WC_STATICW, L"Process RAM: --", 0, 230, 484, 580, 42, ID_A_MEM_LBL);

    // Populate static combos (all 15 themes!)
    const wchar_t* targets[] = {L"All Computer Sound (Master)", L"Microphone", L"App Under Mouse", L"Specific App"};
    HWND zt = GetDlgItem(hwnd, ID_Z_TARGET_COMBO);
    for (auto* t : targets) SendMessageW(zt, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));

    HWND ot = GetDlgItem(hwnd, ID_O_THEME_COMBO);
    for (int i = 0; i < kOsdThemeCount; ++i) {
        SendMessageW(ot, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(osd_theme_name_w(static_cast<OsdTheme>(i))));
    }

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

LRESULT CALLBACK SettingsWindow::gallery_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, self->br_bg_);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DRAWITEM:
            if (lp) self->handle_draw_item(reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
            return TRUE;
        case WM_COMMAND:
            if (HWND p = GetParent(hwnd)) {
                SendMessageW(p, WM_COMMAND, wp, lp);
            }
            return 0;
        case WM_VSCROLL: {
            SCROLLINFO si{};
            si.cbSize = sizeof(si);
            si.fMask = SIF_ALL;
            GetScrollInfo(hwnd, SB_VERT, &si);
            const float sc = self->cbs_.on_get_dpi_scale ? self->cbs_.on_get_dpi_scale() : 1.0f;
            const int step = static_cast<int>(std::lround(48.0f * sc));
            int ny = self->gallery_scroll_y_;
            switch (LOWORD(wp)) {
                case SB_LINEUP: ny -= step; break;
                case SB_LINEDOWN: ny += step; break;
                case SB_PAGEUP: ny -= std::max(step, self->gallery_view_h_ - step); break;
                case SB_PAGEDOWN: ny += std::max(step, self->gallery_view_h_ - step); break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: ny = si.nTrackPos; break;
            }
            self->scroll_gallery_to(ny);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            const float sc = self->cbs_.on_get_dpi_scale ? self->cbs_.on_get_dpi_scale() : 1.0f;
            const short delta = GET_WHEEL_DELTA_WPARAM(wp);
            const int px_scroll = static_cast<int>(std::lround((static_cast<float>(-delta) / 120.0f) * 72.0f * sc));
            self->scroll_gallery_to(self->gallery_scroll_y_ + px_scroll);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void SettingsWindow::scroll_gallery_to(int new_y) {
    if (!gallery_scroll_hwnd_) return;
    const int max_scroll = std::max(0, gallery_content_h_ - gallery_view_h_);
    const int clamped = std::clamp(new_y, 0, max_scroll);
    const int dy = clamped - gallery_scroll_y_;
    if (dy == 0) return;

    gallery_scroll_y_ = clamped;
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_POS;
    si.nPos = gallery_scroll_y_;
    SetScrollInfo(gallery_scroll_hwnd_, SB_VERT, &si, TRUE);

    const float sc = cbs_.on_get_dpi_scale ? cbs_.on_get_dpi_scale() : 1.0f;
    auto px = [sc](int v) { return static_cast<int>(std::lround(v * sc)); };
    HDWP hdwp = BeginDeferWindowPos(kOsdThemeCount);
    for (int i = 0; i < kOsdThemeCount; ++i) {
        if (HWND c = GetDlgItem(gallery_scroll_hwnd_, ID_G_CARD_0 + i)) {
            const int col = i % 3;
            const int row = i / 3;
            hdwp = DeferWindowPos(
                hdwp, c, nullptr,
                px(col * 200), px(row * 142) - gallery_scroll_y_, 0, 0,
                SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE
            );
        }
    }
    EndDeferWindowPos(hdwp);
    InvalidateRect(gallery_scroll_hwnd_, nullptr, FALSE);
}

void SettingsWindow::refresh_gallery_cards() {
    if (!gallery_scroll_hwnd_) return;
    for (int i = 0; i < kOsdThemeCount; ++i) {
        if (HWND c = GetDlgItem(gallery_scroll_hwnd_, ID_G_CARD_0 + i)) {
            InvalidateRect(c, nullptr, FALSE);
        }
    }
}

void SettingsWindow::switch_tab(int idx) {
    current_tab_ = std::clamp(idx, 0, kNavTabCount - 1);
    for (const auto& c : ctrls_) {
        if (c.tab == -1) continue;
        ShowWindow(c.hwnd, (c.tab == current_tab_) ? SW_SHOW : SW_HIDE);
    }
    if (gallery_scroll_hwnd_) {
        ShowWindow(gallery_scroll_hwnd_, (current_tab_ == 3) ? SW_SHOW : SW_HIDE);
    }
    for (int i = 0; i < kNavTabCount; ++i) {
        if (HWND nb = GetDlgItem(hwnd_, ID_NAV_QUICK + i)) {
            InvalidateRect(nb, nullptr, FALSE);
        }
    }
    if (current_tab_ == 3) {
        refresh_gallery_cards();
    }
    if (current_tab_ == 4) {
        refresh_mixer_apps();
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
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
        InvalidateRect(GetDlgItem(hwnd_, ID_M_APP_MUTE), nullptr, FALSE);
    }
}

void SettingsWindow::populate_controls() {
    if (!hwnd_ || !settings_) return;
    populating_ = true;

    const Rect screen = cbs_.on_get_screen_bounds ? cbs_.on_get_screen_bounds() : Rect{0, 0, 1920, 1080};
    if (selected_zone_ >= static_cast<int>(settings_->zones.size())) {
        selected_zone_ = std::max(0, static_cast<int>(settings_->zones.size()) - 1);
    }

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
    wchar_t buf[128]{};
    swprintf(buf, 128, L"%d%%", mv_pct);
    SendMessageW(GetDlgItem(hwnd_, ID_HDR_VOL_SLIDER), TBM_SETPOS, TRUE, mv_pct);
    SetDlgItemTextW(hwnd_, ID_HDR_VOL_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_HDR_MUTE_BTN, master_mute ? L"Unmute" : L"Mute");

    SendMessageW(GetDlgItem(hwnd_, ID_M_MASTER_SLIDER), TBM_SETPOS, TRUE, mv_pct);
    SetDlgItemTextW(hwnd_, ID_M_MASTER_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_M_MASTER_MUTE, master_mute ? L"Unmute" : L"Mute");

    swprintf(buf, 128, L"%d%%", mic_pct);
    SendMessageW(GetDlgItem(hwnd_, ID_M_MIC_SLIDER), TBM_SETPOS, TRUE, mic_pct);
    SetDlgItemTextW(hwnd_, ID_M_MIC_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_M_MIC_MUTE, mic_mute ? L"Unmute" : L"Mute");

    bool any_enabled = false;
    for (const auto& z : settings_->zones) {
        if (z.enabled) any_enabled = true;
    }
    set_owner_toggle(hwnd_, ID_Q_ENABLE_ZONES, any_enabled);
    set_owner_toggle(hwnd_, ID_Q_SHOW_OSD, settings_->osd.enabled);
    const bool auto_on = cbs_.on_is_autostart ? cbs_.on_is_autostart() : settings_->start_at_login;
    set_owner_toggle(hwnd_, ID_Q_AUTOSTART, auto_on);

    HWND zCombo = GetDlgItem(hwnd_, ID_Z_SELECT_COMBO);
    SendMessageW(zCombo, CB_RESETCONTENT, 0, 0);
    for (const auto& z : settings_->zones) {
        SendMessageW(zCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_w(z.name).c_str()));
    }
    if (!settings_->zones.empty()) {
        SendMessageW(zCombo, CB_SETCURSEL, selected_zone_, 0);
        const ScrollZone& z = settings_->zones[static_cast<size_t>(selected_zone_)];

        set_owner_toggle(hwnd_, ID_Q_SHOW_HIGHLIGHT, z.show_highlight);
        set_owner_toggle(hwnd_, ID_Z_SHOW_HIGHLIGHT, z.show_highlight);

        SetDlgItemTextW(hwnd_, ID_Z_NAME_EDIT, utf8_w(z.name).c_str());
        set_owner_toggle(hwnd_, ID_Z_ENABLE_CHK, z.enabled);

        for (int e = 0; e < 4; ++e) {
            const bool active_edge = (static_cast<int>(z.edge) == e);
            set_owner_toggle(hwnd_, ID_Z_EDGE_BOTTOM + e, active_edge);
            set_owner_toggle(hwnd_, ID_Q_EDGE_BOTTOM + e, active_edge);
        }

        HWND hSl = GetDlgItem(hwnd_, ID_Z_HEIGHT_SLIDER);
        SendMessageW(hSl, TBM_SETRANGE, TRUE, MAKELPARAM(16, screen.height));
        SendMessageW(hSl, TBM_SETPOS, TRUE, std::clamp(z.rect.height, 16, screen.height));
        swprintf(buf, 128, L"%d", z.rect.height);
        SetDlgItemTextW(hwnd_, ID_Z_HEIGHT_EDIT, buf);

        HWND wSl = GetDlgItem(hwnd_, ID_Z_WIDTH_SLIDER);
        SendMessageW(wSl, TBM_SETRANGE, TRUE, MAKELPARAM(16, screen.width));
        SendMessageW(wSl, TBM_SETPOS, TRUE, std::clamp(z.rect.width, 16, screen.width));
        swprintf(buf, 128, L"%d", z.rect.width);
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
        swprintf(buf, 128, L"%d%%", z.step);
        SetDlgItemTextW(hwnd_, ID_Z_STEP_LBL, buf);
        set_owner_toggle(hwnd_, ID_Z_MID_MUTE, z.middle_click_mute);
        set_owner_toggle(hwnd_, ID_Z_INVERT, z.invert);

        const int min_p = static_cast<int>(std::lround(z.min_volume * 100.0f));
        const int max_p = static_cast<int>(std::lround(z.max_volume * 100.0f));
        SendMessageW(GetDlgItem(hwnd_, ID_A_MIN_SLIDER), TBM_SETPOS, TRUE, min_p);
        SendMessageW(GetDlgItem(hwnd_, ID_A_MAX_SLIDER), TBM_SETPOS, TRUE, max_p);
        swprintf(buf, 128, L"%d%%", min_p);
        SetDlgItemTextW(hwnd_, ID_A_MIN_LBL, buf);
        swprintf(buf, 128, L"%d%%", max_p);
        SetDlgItemTextW(hwnd_, ID_A_MAX_LBL, buf);

        int soft_idx = 0;
        if (z.soft_start_limit > 0.001f) {
            if (z.soft_start_limit <= 0.06f) soft_idx = 1;
            else if (z.soft_start_limit <= 0.09f) soft_idx = 2;
            else if (z.soft_start_limit <= 0.12f) soft_idx = 3;
            else soft_idx = 4;
        }
        SendMessageW(GetDlgItem(hwnd_, ID_A_SOFT_COMBO), CB_SETCURSEL, soft_idx, 0);
        set_owner_toggle(hwnd_, ID_A_ACCEL_CHK, z.acceleration);
    }

    // Volume Popup tab + Gallery controls
    set_owner_toggle(hwnd_, ID_O_ENABLE, settings_->osd.enabled);
    SendMessageW(GetDlgItem(hwnd_, ID_O_THEME_COMBO), CB_SETCURSEL, static_cast<int>(settings_->osd.theme), 0);
    SendMessageW(GetDlgItem(hwnd_, ID_O_POS_COMBO), CB_SETCURSEL, static_cast<int>(settings_->osd.position), 0);
    SendMessageW(GetDlgItem(hwnd_, ID_O_DUR_SLIDER), TBM_SETPOS, TRUE, settings_->osd.duration_ms);
    swprintf(buf, 128, L"%.1f sec", settings_->osd.duration_ms / 1000.0f);
    SetDlgItemTextW(hwnd_, ID_O_DUR_LBL, buf);

    set_owner_toggle(hwnd_, ID_O_FS_HIDE_CHK, settings_->osd.hide_in_fullscreen);
    set_owner_toggle(hwnd_, ID_O_TARGET_CHK, settings_->osd.show_target);
    set_owner_toggle(hwnd_, ID_O_PCT_CHK, settings_->osd.show_percentage);

    const int gp = static_cast<int>(std::lround(gallery_preview_vol_ * 100.0f));
    SendMessageW(GetDlgItem(hwnd_, ID_G_VOL_SLIDER), TBM_SETPOS, TRUE, gp);
    swprintf(buf, 128, L"%d%%", gp);
    SetDlgItemTextW(hwnd_, ID_G_VOL_LBL, buf);
    SetDlgItemTextW(hwnd_, ID_G_MUTE_BTN, gallery_preview_muted_ ? L"Unmute" : L"Mute");

    // Repaint accent pills
    for (int id = ID_O_ACCENT_BLUE; id <= ID_O_ACCENT_PURPLE; ++id) {
        if (HWND b = GetDlgItem(hwnd_, id)) InvalidateRect(b, nullptr, FALSE);
    }
    refresh_gallery_cards();

    // Advanced Night & Global
    set_owner_toggle(hwnd_, ID_A_NIGHT_CHK, settings_->night_mode.enabled);
    swprintf(buf, 128, L"%d", settings_->night_mode.start_hour);
    SetDlgItemTextW(hwnd_, ID_A_NIGHT_START, buf);
    swprintf(buf, 128, L"%d", settings_->night_mode.end_hour);
    SetDlgItemTextW(hwnd_, ID_A_NIGHT_END, buf);
    const int ncap = static_cast<int>(std::lround(settings_->night_mode.max_volume * 100.0f));
    SendMessageW(GetDlgItem(hwnd_, ID_A_NIGHT_CAP_SLIDER), TBM_SETPOS, TRUE, ncap);
    swprintf(buf, 128, L"%d%%", ncap);
    SetDlgItemTextW(hwnd_, ID_A_NIGHT_CAP_LBL, buf);

    set_owner_toggle(hwnd_, ID_A_FS_PAUSE_CHK, settings_->disable_in_fullscreen);

    const bool panicked = cbs_.on_is_panic ? cbs_.on_is_panic() : false;
    SetDlgItemTextW(hwnd_, ID_A_PANIC_BTN, panicked ? L"Resume Mouse Hooks" : L"Emergency Stop Hooks");

    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        const double mb = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        swprintf(buf, 128, L"Process RAM (with Web3 Native UI open): %.1f MB  |  %d Built-in OSD Themes  |  Zero WebView2", mb, kOsdThemeCount);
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

    if (id >= ID_NAV_QUICK && id < ID_NAV_QUICK + kNavTabCount) {
        switch_tab(id - ID_NAV_QUICK);
        populate_controls();
        return;
    }

    if (id >= ID_G_CARD_0 && id < ID_G_CARD_0 + kOsdThemeCount) {
        const int theme_idx = id - ID_G_CARD_0;
        if (theme_idx >= 0 && theme_idx < kOsdThemeCount) {
            settings_->osd.theme = static_cast<OsdTheme>(theme_idx);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            if (cbs_.on_preview_osd_custom) {
                cbs_.on_preview_osd_custom(gallery_preview_vol_, gallery_preview_muted_);
            } else if (cbs_.on_preview_osd) {
                cbs_.on_preview_osd();
            }
        }
        return;
    }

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
            const bool on = !get_owner_toggle(hwnd_, ID_Q_ENABLE_ZONES);
            for (auto& z : settings_->zones) z.enabled = on;
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }
        case ID_Q_SHOW_HIGHLIGHT:
        case ID_Z_SHOW_HIGHLIGHT: {
            if (settings_->zones.empty()) return;
            const bool show = !get_owner_toggle(hwnd_, id);
            settings_->zones[static_cast<size_t>(selected_zone_)].show_highlight = show;
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }
        case ID_Q_AUTOSTART: {
            const bool on = !get_owner_toggle(hwnd_, ID_Q_AUTOSTART);
            settings_->start_at_login = on;
            if (cbs_.on_set_autostart) cbs_.on_set_autostart(on);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        }
        case ID_Q_SHOW_OSD:
        case ID_O_ENABLE: {
            settings_->osd.enabled = !get_owner_toggle(hwnd_, id);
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
                settings_->zones[static_cast<size_t>(selected_zone_)].enabled = !get_owner_toggle(hwnd_, ID_Z_ENABLE_CHK);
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
                settings_->zones[static_cast<size_t>(selected_zone_)].middle_click_mute = !get_owner_toggle(hwnd_, ID_Z_MID_MUTE);
                if (cbs_.on_save) cbs_.on_save(*settings_);
                populate_controls();
            }
            return;
        case ID_Z_INVERT:
            if (!settings_->zones.empty()) {
                settings_->zones[static_cast<size_t>(selected_zone_)].invert = !get_owner_toggle(hwnd_, ID_Z_INVERT);
                if (cbs_.on_save) cbs_.on_save(*settings_);
                populate_controls();
            }
            return;

        // Volume Popup tab
        case ID_O_THEME_COMBO:
            if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(GetDlgItem(hwnd_, ID_O_THEME_COMBO), CB_GETCURSEL, 0, 0));
                settings_->osd.theme = static_cast<OsdTheme>(std::clamp(sel, 0, kOsdThemeCount - 1));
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
        case ID_O_ACCENT_BLUE:   settings_->osd.accent_rgb = 0x38BDF8; if (cbs_.on_save) cbs_.on_save(*settings_); populate_controls(); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_INDIGO: settings_->osd.accent_rgb = 0x818CF8; if (cbs_.on_save) cbs_.on_save(*settings_); populate_controls(); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_GREEN:  settings_->osd.accent_rgb = 0x10B981; if (cbs_.on_save) cbs_.on_save(*settings_); populate_controls(); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_ROSE:   settings_->osd.accent_rgb = 0xF43F5E; if (cbs_.on_save) cbs_.on_save(*settings_); populate_controls(); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_AMBER:  settings_->osd.accent_rgb = 0xF59E0B; if (cbs_.on_save) cbs_.on_save(*settings_); populate_controls(); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;
        case ID_O_ACCENT_PURPLE: settings_->osd.accent_rgb = 0x8B5CF6; if (cbs_.on_save) cbs_.on_save(*settings_); populate_controls(); if (cbs_.on_preview_osd) cbs_.on_preview_osd(); return;

        case ID_O_FS_HIDE_CHK:
            settings_->osd.hide_in_fullscreen = !get_owner_toggle(hwnd_, ID_O_FS_HIDE_CHK);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        case ID_O_TARGET_CHK:
            settings_->osd.show_target = !get_owner_toggle(hwnd_, ID_O_TARGET_CHK);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        case ID_O_PCT_CHK:
            settings_->osd.show_percentage = !get_owner_toggle(hwnd_, ID_O_PCT_CHK);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;

        // OSD Gallery Page controls
        case ID_G_MUTE_BTN:
            gallery_preview_muted_ = !gallery_preview_muted_;
            populate_controls();
            if (cbs_.on_preview_osd_custom) cbs_.on_preview_osd_custom(gallery_preview_vol_, gallery_preview_muted_);
            return;
        case ID_G_POP_BTN:
            if (cbs_.on_preview_osd_custom) cbs_.on_preview_osd_custom(gallery_preview_vol_, gallery_preview_muted_);
            else if (cbs_.on_preview_osd) cbs_.on_preview_osd();
            return;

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
                    InvalidateRect(GetDlgItem(hwnd_, ID_M_APP_MUTE), nullptr, FALSE);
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
                    InvalidateRect(GetDlgItem(hwnd_, ID_M_APP_MUTE), nullptr, FALSE);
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
                settings_->zones[static_cast<size_t>(selected_zone_)].acceleration = !get_owner_toggle(hwnd_, ID_A_ACCEL_CHK);
                if (cbs_.on_save) cbs_.on_save(*settings_);
                populate_controls();
            }
            return;
        case ID_A_NIGHT_CHK:
            settings_->night_mode.enabled = !get_owner_toggle(hwnd_, ID_A_NIGHT_CHK);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        case ID_A_NIGHT_APPLY:
            settings_->night_mode.start_hour = std::clamp(_wtoi(get_ctrl_w(hwnd_, ID_A_NIGHT_START).c_str()), 0, 23);
            settings_->night_mode.end_hour = std::clamp(_wtoi(get_ctrl_w(hwnd_, ID_A_NIGHT_END).c_str()), 0, 23);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
            return;
        case ID_A_FS_PAUSE_CHK:
            settings_->disable_in_fullscreen = !get_owner_toggle(hwnd_, ID_A_FS_PAUSE_CHK);
            if (cbs_.on_save) cbs_.on_save(*settings_);
            populate_controls();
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
            InvalidateRect(hwnd_, nullptr, FALSE);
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

        case ID_G_VOL_SLIDER:
            gallery_preview_vol_ = std::clamp(pos / 100.0f, 0.0f, 1.0f);
            swprintf(buf, 32, L"%d%%", pos);
            SetDlgItemTextW(hwnd_, ID_G_VOL_LBL, buf);
            refresh_gallery_cards();
            return;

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
