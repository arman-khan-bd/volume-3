#include "mouse_hook.hpp"
#include "../ui/osd_window.hpp"

#include <objbase.h>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <unordered_map>

namespace v3 {

static constexpr UINT WM_APP_WATCHDOG_PING = WM_USER + 402;
static constexpr UINT WM_APP_WORKER_EVT = WM_USER + 403;

struct PendingWheelMsg {
    std::string zone_id;
    int delta = 0;
    bool is_mute_click = false;
};

static std::atomic<HHOOK> g_hhook{nullptr};
static std::atomic<bool> g_panic{false};
static std::atomic<uint64_t> g_last_heartbeat_ms{0};
static MouseHookManager* g_instance = nullptr;

static std::mutex g_queue_mu;
static std::condition_variable g_queue_cv;
static std::deque<PendingWheelMsg> g_queue;

static uint64_t now_epoch_ms() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

LRESULT CALLBACK MouseHookManager::low_level_mouse_proc(int nCode, WPARAM wp, LPARAM lp) {
    if (nCode < 0 || g_panic.load(std::memory_order_relaxed) || !g_instance) {
        return CallNextHookEx(nullptr, nCode, wp, lp);
    }

    if (wp == WM_MOUSEWHEEL || wp == WM_MBUTTONDOWN) {
        const auto* info = reinterpret_cast<const MSLLHOOKSTRUCT*>(lp);
        const int px = info->pt.x;
        const int py = info->pt.y;

        ScrollZone matched;
        bool has_match = false;
        bool disable_fs = false;
        {
            std::lock_guard<std::mutex> lock(g_instance->settings_mu_);
            if (const ScrollZone* z = hit_test(g_instance->settings_.zones, px, py)) {
                matched = *z;
                has_match = true;
                disable_fs = g_instance->settings_.disable_in_fullscreen;
            }
        }

        if (has_match) {
            if (disable_fs && OsdWindow::is_foreground_fullscreen()) {
                return CallNextHookEx(nullptr, nCode, wp, lp);
            }
            if (wp == WM_MBUTTONDOWN && !matched.middle_click_mute) {
                return CallNextHookEx(nullptr, nCode, wp, lp);
            }

            PendingWheelMsg msg;
            msg.zone_id = matched.id;
            msg.is_mute_click = (wp == WM_MBUTTONDOWN);
            msg.delta = msg.is_mute_click ? 0 : static_cast<int>(GET_WHEEL_DELTA_WPARAM(info->mouseData));

            {
                std::lock_guard<std::mutex> ql(g_queue_mu);
                if (g_queue.size() < 64) {
                    g_queue.push_back(std::move(msg));
                }
            }
            g_queue_cv.notify_one();
            return 1; // Swallow wheel / mute event inside zone
        }
    }

    return CallNextHookEx(nullptr, nCode, wp, lp);
}

MouseHookManager::~MouseHookManager() {
    stop();
}

void MouseHookManager::update_settings(const Settings& s) {
    std::lock_guard<std::mutex> lock(settings_mu_);
    settings_ = s;
}

void MouseHookManager::trigger_panic() {
    panic_.store(true);
    g_panic.store(true);
    if (HHOOK h = g_hhook.exchange(nullptr)) {
        UnhookWindowsHookEx(h);
    }
}

void MouseHookManager::resume_from_panic() {
    if (!panic_.load()) return;
    stop();
    panic_.store(false);
    g_panic.store(false);
    start(audio_, on_osd_);
}

bool MouseHookManager::start(WasapiAudioController* audio, OsdTriggerCb on_osd) {
    if (running_.load()) return true;
    audio_ = audio;
    on_osd_ = std::move(on_osd);
    g_instance = this;
    g_panic.store(false);
    panic_.store(false);
    running_.store(true);
    g_last_heartbeat_ms.store(now_epoch_ms());

    worker_thread_ = std::thread(&MouseHookManager::worker_thread_fn, this);
    hook_thread_ = std::thread(&MouseHookManager::hook_thread_fn, this);
    watchdog_thread_ = std::thread(&MouseHookManager::watchdog_thread_fn, this);
    return true;
}

void MouseHookManager::stop() {
    if (!running_.exchange(false)) return;

    if (HHOOK h = g_hhook.exchange(nullptr)) {
        UnhookWindowsHookEx(h);
    }
    if (hook_thread_id_ != 0) {
        PostThreadMessageW(hook_thread_id_, WM_QUIT, 0, 0);
    }
    g_queue_cv.notify_all();

    if (hook_thread_.joinable()) hook_thread_.join();
    if (worker_thread_.joinable()) worker_thread_.join();
    if (watchdog_thread_.joinable()) watchdog_thread_.join();
    hook_thread_id_ = 0;
    g_instance = nullptr;
}

void MouseHookManager::hook_thread_fn() {
    hook_thread_id_ = GetCurrentThreadId();
    HHOOK h = SetWindowsHookExW(WH_MOUSE_LL, low_level_mouse_proc, GetModuleHandleW(nullptr), 0);
    g_hhook.store(h);

    MSG msg{};
    while (running_.load() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_APP_WATCHDOG_PING) {
            g_last_heartbeat_ms.store(now_epoch_ms());
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (HHOOK cur = g_hhook.exchange(nullptr)) {
        UnhookWindowsHookEx(cur);
    }
}

void MouseHookManager::watchdog_thread_fn() {
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(4));
        if (!running_.load() || panic_.load()) break;

        if (hook_thread_id_ != 0 && g_hhook.load() != nullptr) {
            PostThreadMessageW(hook_thread_id_, WM_APP_WATCHDOG_PING, 0, 0);
            const uint64_t elapsed = now_epoch_ms() - g_last_heartbeat_ms.load();
            if (elapsed > 12000) {
                trigger_panic();
                break;
            }
        }
    }
}

void MouseHookManager::worker_thread_fn() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::unordered_map<std::string, uint64_t> last_times;

    while (running_.load()) {
        PendingWheelMsg evt;
        {
            std::unique_lock<std::mutex> lock(g_queue_mu);
            g_queue_cv.wait(lock, [this]() { return !running_.load() || !g_queue.empty(); });
            if (!running_.load()) break;
            evt = std::move(g_queue.front());
            g_queue.pop_front();
        }

        ScrollZone zone;
        TimeProfile night;
        bool found = false;
        {
            std::lock_guard<std::mutex> lock(settings_mu_);
            for (const auto& z : settings_.zones) {
                if (z.id == evt.zone_id) {
                    zone = z;
                    found = true;
                    break;
                }
            }
            night = settings_.night_mode;
        }
        if (!found || !audio_) continue;

        TargetKind tkind = zone.target_kind;
        std::string tapp = zone.target_app;
        std::string label = zone.name;

        if (tkind == TargetKind::AppUnderCursor) {
            POINT pt{};
            GetCursorPos(&pt);
            std::string under = WasapiAudioController::process_name_at_point(pt.x, pt.y);
            if (!under.empty()) {
                tkind = TargetKind::App;
                tapp = under;
                label = under;
            } else {
                tkind = TargetKind::Master;
                label = "Master Volume";
            }
        }

        if (evt.is_mute_click) {
            bool cur_mute = false;
            if (!audio_->get_mute(tkind, tapp, cur_mute)) {
                tkind = TargetKind::Master;
                label = "Master Volume";
                if (!audio_->get_mute(tkind, "", cur_mute)) continue;
            }
            audio_->set_mute(tkind, tapp, !cur_mute);
            float cur_vol = 0.0f;
            audio_->get_volume(tkind, tapp, cur_vol);
            if (on_osd_) {
                on_osd_(HookVolumeEvent{cur_vol, !cur_mute, label});
            }
            continue;
        }

        float curr_vol = 0.0f;
        if (!audio_->get_volume(tkind, tapp, curr_vol)) {
            if (tkind == TargetKind::App) {
                tkind = TargetKind::Master;
                tapp.clear();
                label = "Master Volume";
                if (!audio_->get_volume(tkind, "", curr_vol)) continue;
            } else {
                continue;
            }
        }

        const uint64_t now_ms = now_epoch_ms();
        uint64_t delta_ms = 1000;
        if (auto it = last_times.find(zone.id); it != last_times.end()) {
            delta_ms = now_ms - it->second;
        }
        last_times[zone.id] = now_ms;

        const float accel = calculate_accel_multiplier(delta_ms, zone.acceleration);
        const bool up = evt.delta > 0;
        const float raw_next = calculate_step_volume(curr_vol, zone.step, up, zone.invert, accel);

        SYSTEMTIME lt{};
        GetLocalTime(&lt);
        const float night_cap = night.is_active_at_hour(lt.wHour) ? night.max_volume : 0.0f;
        const float final_vol = apply_volume_limits(
            raw_next,
            curr_vol,
            zone.min_volume,
            zone.max_volume,
            zone.soft_start_limit,
            night_cap
        );

        if (audio_->set_volume(tkind, tapp, final_vol) && on_osd_) {
            on_osd_(HookVolumeEvent{final_vol, false, label});
        }
    }

    CoUninitialize();
}

} // namespace v3
