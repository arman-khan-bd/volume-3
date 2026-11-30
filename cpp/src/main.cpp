#include "audio/wasapi_audio.hpp"
#include "core/config.hpp"
#include "core/types.hpp"
#include "input/mouse_hook.hpp"
#include "ui/highlight_window.hpp"
#include "ui/osd_window.hpp"
#include "ui/settings_window.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <commctrl.h>
#include <shellapi.h>

#include <cmath>
#include <cstdio>
#include <cwchar>
#include <memory>
#include <mutex>
#include <string>

namespace {

constexpr UINT WM_APP_TRAY = WM_APP + 10;
constexpr UINT WM_APP_SHOW_OSD = WM_APP + 11;
constexpr UINT WM_APP_VOL_SYNC = WM_APP + 12;
constexpr UINT WM_APP_OPEN_SETTINGS = WM_APP + 13;

constexpr int HK_TOGGLE_HIGHLIGHT = 1;
constexpr int HK_PANIC = 2;

enum TrayCmd : UINT {
    CMD_SETTINGS = 3001,
    CMD_HIGHLIGHT,
    CMD_TOGGLE_ZONES,
    CMD_TEST_OSD,
    CMD_PANIC,
    CMD_QUIT,
};

struct AppContext {
    HWND host_hwnd = nullptr;
    NOTIFYICONDATAW nid{};

    v3::Settings settings;
    v3::WasapiAudioController audio;
    v3::MouseHookManager hook;
    v3::HighlightManager highlights;
    v3::OsdWindow osd;
    v3::SettingsWindow settings_win;

    std::mutex osd_mu;
    v3::OsdDisplayParams pending_osd;

    std::mutex sync_mu;
    int last_pct = 50;
    bool last_muted = false;
};

v3::Rect get_primary_screen_bounds() {
    HMONITOR mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        return {
            static_cast<int>(mi.rcMonitor.left),
            static_cast<int>(mi.rcMonitor.top),
            static_cast<int>(mi.rcMonitor.right - mi.rcMonitor.left),
            static_cast<int>(mi.rcMonitor.bottom - mi.rcMonitor.top),
        };
    }
    return {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
}

float get_system_dpi_scale() {
    return std::max(1.0f, static_cast<float>(GetDpiForSystem()) / 96.0f);
}

bool is_autostart_registered() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD sz = 0;
    LONG res = RegQueryValueExW(key, L"Volume 3", nullptr, &type, nullptr, &sz);
    RegCloseKey(key);
    return res == ERROR_SUCCESS && sz > 2;
}

bool set_autostart_registered(bool enable) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &key) != ERROR_SUCCESS) {
        return false;
    }
    LONG res = ERROR_SUCCESS;
    if (enable) {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring cmd = std::wstring(L"\"") + exe + L"\" --minimized";
        res = RegSetValueExW(
            key,
            L"Volume 3",
            0,
            REG_SZ,
            reinterpret_cast<const BYTE*>(cmd.c_str()),
            static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))
        );
    } else {
        res = RegDeleteValueW(key, L"Volume 3");
        if (res == ERROR_FILE_NOT_FOUND) res = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return res == ERROR_SUCCESS;
}

void update_tray_tooltip(AppContext* ctx, int pct, bool muted) {
    if (!ctx || !ctx->host_hwnd) return;
    if (ctx->hook.is_panic()) {
        swprintf(ctx->nid.szTip, 128, L"Volume 3 [PAUSED - Emergency Stop]");
    } else if (muted) {
        swprintf(ctx->nid.szTip, 128, L"Volume 3 - %d%% (Muted)", pct);
    } else {
        swprintf(ctx->nid.szTip, 128, L"Volume 3 - %d%%", pct);
    }
    Shell_NotifyIconW(NIM_MODIFY, &ctx->nid);
}

void apply_and_save(AppContext* ctx, const v3::Settings& s) {
    ctx->settings = s;
    v3::ConfigStore::save(ctx->settings);
    ctx->hook.update_settings(ctx->settings);
    ctx->highlights.sync(ctx->settings.zones);
}

void open_settings_ui(AppContext* ctx) {
    v3::SettingsCallbacks cbs;
    cbs.on_save = [ctx](const v3::Settings& s) {
        apply_and_save(ctx, s);
    };
    cbs.on_live_rect = [ctx](const std::string& id, const v3::Rect& r, bool show) {
        for (auto& z : ctx->settings.zones) {
            if (z.id == id) {
                z.rect = r;
                break;
            }
        }
        ctx->hook.update_settings(ctx->settings);
        ctx->highlights.update_rect(id, r, show);
    };
    cbs.on_preview_osd = [ctx]() {
        float v = 0.65f;
        bool m = false;
        ctx->audio.get_volume(v3::TargetKind::Master, "", v);
        ctx->audio.get_mute(v3::TargetKind::Master, "", m);
        ctx->osd.show({ctx->settings.osd, v, m, "Master Volume", true});
    };
    cbs.on_preview_osd_custom = [ctx](float v, bool m) {
        ctx->osd.show({ctx->settings.osd, v, m, "Master Volume", true});
    };
    cbs.on_set_autostart = [](bool en) {
        set_autostart_registered(en);
    };
    cbs.on_is_autostart = []() {
        return is_autostart_registered();
    };
    cbs.on_is_panic = [ctx]() {
        return ctx->hook.is_panic();
    };
    cbs.on_toggle_panic = [ctx]() {
        if (ctx->hook.is_panic()) ctx->hook.resume_from_panic();
        else ctx->hook.trigger_panic();
        update_tray_tooltip(ctx, ctx->last_pct, ctx->last_muted);
    };
    cbs.on_reset_defaults = [ctx]() {
        v3::Settings def = v3::ConfigStore::default_settings(get_primary_screen_bounds(), get_system_dpi_scale());
        apply_and_save(ctx, def);
    };
    cbs.on_get_screen_bounds = []() {
        return get_primary_screen_bounds();
    };
    cbs.on_get_dpi_scale = []() {
        return get_system_dpi_scale();
    };

    ctx->settings_win.open(ctx->host_hwnd, &ctx->settings, &ctx->audio, std::move(cbs));
}

void show_tray_menu(AppContext* ctx) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    bool any_enabled = false;
    bool any_highlighted = false;
    for (const auto& z : ctx->settings.zones) {
        if (z.enabled) any_enabled = true;
        if (z.show_highlight) any_highlighted = true;
    }

    AppendMenuW(menu, MF_STRING, CMD_SETTINGS, L"Open Settings...");
    AppendMenuW(menu, MF_STRING | (any_highlighted ? MF_CHECKED : 0), CMD_HIGHLIGHT, L"Show Area Highlight (Ctrl+Alt+V)");
    AppendMenuW(menu, MF_STRING | (any_enabled ? MF_CHECKED : 0), CMD_TOGGLE_ZONES, L"Enable Scroll Areas");
    AppendMenuW(menu, MF_STRING, CMD_TEST_OSD, L"Preview Volume Popup");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(
        menu,
        MF_STRING,
        CMD_PANIC,
        ctx->hook.is_panic() ? L"Resume Mouse Hooks" : L"Emergency Stop Hooks (Ctrl+Alt+Shift+Esc)"
    );
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CMD_QUIT, L"Quit Volume 3");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(ctx->host_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, ctx->host_hwnd, nullptr);
    PostMessageW(ctx->host_hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

LRESULT CALLBACK host_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = reinterpret_cast<AppContext*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!ctx && msg != WM_NCCREATE) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return TRUE;
        }
        case WM_APP_TRAY:
            if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
                open_settings_ui(ctx);
            } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                show_tray_menu(ctx);
            }
            return 0;

        case WM_APP_OPEN_SETTINGS:
            open_settings_ui(ctx);
            return 0;

        case WM_APP_SHOW_OSD: {
            v3::OsdDisplayParams p;
            {
                std::lock_guard<std::mutex> lock(ctx->osd_mu);
                p = ctx->pending_osd;
            }
            ctx->osd.show(p);
            return 0;
        }

        case WM_APP_VOL_SYNC: {
            int pct = 0;
            bool muted = false;
            {
                std::lock_guard<std::mutex> lock(ctx->sync_mu);
                pct = ctx->last_pct;
                muted = ctx->last_muted;
            }
            update_tray_tooltip(ctx, pct, muted);
            ctx->settings_win.notify_volume_changed();
            return 0;
        }

        case WM_HOTKEY:
            if (wp == HK_TOGGLE_HIGHLIGHT) {
                bool next = true;
                if (!ctx->settings.zones.empty()) {
                    next = !ctx->settings.zones[0].show_highlight;
                }
                for (auto& z : ctx->settings.zones) z.show_highlight = next;
                apply_and_save(ctx, ctx->settings);
            } else if (wp == HK_PANIC) {
                if (ctx->hook.is_panic()) ctx->hook.resume_from_panic();
                else ctx->hook.trigger_panic();
                update_tray_tooltip(ctx, ctx->last_pct, ctx->last_muted);
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case CMD_SETTINGS: open_settings_ui(ctx); break;
                case CMD_HIGHLIGHT: {
                    bool next = ctx->settings.zones.empty() ? false : !ctx->settings.zones[0].show_highlight;
                    for (auto& z : ctx->settings.zones) z.show_highlight = next;
                    apply_and_save(ctx, ctx->settings);
                    break;
                }
                case CMD_TOGGLE_ZONES: {
                    bool any_on = false;
                    for (const auto& z : ctx->settings.zones) if (z.enabled) any_on = true;
                    for (auto& z : ctx->settings.zones) z.enabled = !any_on;
                    apply_and_save(ctx, ctx->settings);
                    break;
                }
                case CMD_TEST_OSD: {
                    float v = 0.65f;
                    bool m = false;
                    ctx->audio.get_volume(v3::TargetKind::Master, "", v);
                    ctx->audio.get_mute(v3::TargetKind::Master, "", m);
                    ctx->osd.show({ctx->settings.osd, v, m, "Master Volume", true});
                    break;
                }
                case CMD_PANIC:
                    if (ctx->hook.is_panic()) ctx->hook.resume_from_panic();
                    else ctx->hook.trigger_panic();
                    update_tray_tooltip(ctx, ctx->last_pct, ctx->last_muted);
                    break;
                case CMD_QUIT:
                    PostQuitMessage(0);
                    break;
            }
            return 0;

        case WM_DESTROY:
            Shell_NotifyIconW(NIM_DELETE, &ctx->nid);
            UnregisterHotKey(hwnd, HK_TOGGLE_HIGHLIGHT);
            UnregisterHotKey(hwnd, HK_PANIC);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int) {
    HANDLE single_mtx = CreateMutexW(nullptr, TRUE, L"Local\\Volume3CppSingleInstanceMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(L"V3CppTrayHost", nullptr)) {
            PostMessageW(existing, WM_APP_OPEN_SETTINGS, 0, 0);
        }
        if (single_mtx) CloseHandle(single_mtx);
        return 0;
    }

    const bool start_minimized = (lpCmdLine && wcsstr(lpCmdLine, L"--minimized") != nullptr);
    const bool test_osd_flag = (lpCmdLine && wcsstr(lpCmdLine, L"--test-osd") != nullptr);

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_TAB_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    auto ctx = std::make_unique<AppContext>();
    ctx->audio.init();
    ctx->settings = v3::ConfigStore::load_or_default(get_primary_screen_bounds(), get_system_dpi_scale());

    if (ctx->settings.start_at_login && !is_autostart_registered()) {
        set_autostart_registered(true);
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = host_wnd_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"V3CppTrayHost";
    RegisterClassW(&wc);

    ctx->host_hwnd = CreateWindowExW(
        0,
        L"V3CppTrayHost",
        L"Volume 3 Host",
        0,
        0, 0, 0, 0,
        HWND_MESSAGE,
        nullptr,
        hInst,
        ctx.get()
    );

    // Tray icon
    ctx->nid.cbSize = sizeof(NOTIFYICONDATAW);
    ctx->nid.hWnd = ctx->host_hwnd;
    ctx->nid.uID = 1;
    ctx->nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    ctx->nid.uCallbackMessage = WM_APP_TRAY;
    ctx->nid.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101));
    swprintf(ctx->nid.szTip, 128, L"Volume 3 - Ready");
    Shell_NotifyIconW(NIM_ADD, &ctx->nid);

    // Global hotkeys
    RegisterHotKey(ctx->host_hwnd, HK_TOGGLE_HIGHLIGHT, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'V');
    RegisterHotKey(ctx->host_hwnd, HK_PANIC, MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_ESCAPE);

    ctx->osd.init(ctx->host_hwnd);
    ctx->highlights.sync(ctx->settings.zones);

    // Sync initial master volume to tray tooltip & subscribe to external OS changes
    float init_v = 0.5f;
    bool init_m = false;
    ctx->audio.get_volume(v3::TargetKind::Master, "", init_v);
    ctx->audio.get_mute(v3::TargetKind::Master, "", init_m);
    ctx->last_pct = static_cast<int>(std::lround(init_v * 100.0f));
    ctx->last_muted = init_m;
    update_tray_tooltip(ctx.get(), ctx->last_pct, ctx->last_muted);

    AppContext* raw_ctx = ctx.get();
    ctx->audio.set_change_callback([raw_ctx](float v, bool m) {
        {
            std::lock_guard<std::mutex> lock(raw_ctx->sync_mu);
            raw_ctx->last_pct = static_cast<int>(std::lround(v * 100.0f));
            raw_ctx->last_muted = m;
        }
        PostMessageW(raw_ctx->host_hwnd, WM_APP_VOL_SYNC, 0, 0);
    });

    ctx->hook.update_settings(ctx->settings);
    ctx->hook.start(&ctx->audio, [raw_ctx](const v3::HookVolumeEvent& evt) {
        {
            std::lock_guard<std::mutex> lock(raw_ctx->osd_mu);
            raw_ctx->pending_osd = {raw_ctx->settings.osd, evt.volume, evt.muted, evt.target_label, false};
        }
        PostMessageW(raw_ctx->host_hwnd, WM_APP_SHOW_OSD, 0, 0);
    });

    if (test_osd_flag) {
        ctx->osd.show({ctx->settings.osd, init_v, init_m, "Master Volume", true});
    } else if (!start_minimized) {
        open_settings_ui(ctx.get());
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    ctx->settings_win.close();
    ctx->highlights.destroy_all();
    ctx->hook.stop();
    ctx->audio.shutdown();
    DestroyWindow(ctx->host_hwnd);
    CoUninitialize();
    if (single_mtx) CloseHandle(single_mtx);
    return 0;
}
