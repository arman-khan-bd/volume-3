#pragma once

#include "../audio/wasapi_audio.hpp"
#include "../core/types.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace v3 {

struct HookVolumeEvent {
    float volume = 0.0f;
    bool muted = false;
    std::string target_label;
};

/// Installs a dedicated WH_MOUSE_LL thread with safety watchdog & lock-free hit-testing.
class MouseHookManager {
public:
    using OsdTriggerCb = std::function<void(const HookVolumeEvent&)>;

    MouseHookManager() = default;
    ~MouseHookManager();

    bool start(WasapiAudioController* audio, OsdTriggerCb on_osd);
    void stop();

    void update_settings(const Settings& s);
    bool is_panic() const noexcept { return panic_.load(); }
    void trigger_panic();
    void resume_from_panic();

private:
    static LRESULT CALLBACK low_level_mouse_proc(int nCode, WPARAM wp, LPARAM lp);
    void hook_thread_fn();
    void worker_thread_fn();
    void watchdog_thread_fn();

    WasapiAudioController* audio_ = nullptr;
    OsdTriggerCb on_osd_;

    std::mutex settings_mu_;
    Settings settings_;

    std::thread hook_thread_;
    std::thread worker_thread_;
    std::thread watchdog_thread_;

    std::atomic<bool> running_{false};
    std::atomic<bool> panic_{false};
    DWORD hook_thread_id_ = 0;
};

} // namespace v3
