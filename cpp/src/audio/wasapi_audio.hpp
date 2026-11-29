#pragma once

#include "../core/types.hpp"
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

struct IMMDeviceEnumerator;
struct IAudioEndpointVolume;

namespace v3 {

struct AppAudioSession {
    std::string id;   // Process friendly name (stable across restarts)
    std::string name;
    float volume = 1.0f;
    bool muted = false;
};

class WasapiAudioController {
public:
    using VolumeCallback = std::function<void(float, bool)>;

    WasapiAudioController();
    ~WasapiAudioController();

    WasapiAudioController(const WasapiAudioController&) = delete;
    WasapiAudioController& operator=(const WasapiAudioController&) = delete;

    bool init();
    void shutdown();

    bool get_volume(TargetKind kind, const std::string& app_name, float& out_vol);
    bool set_volume(TargetKind kind, const std::string& app_name, float level);
    bool get_mute(TargetKind kind, const std::string& app_name, bool& out_muted);
    bool set_mute(TargetKind kind, const std::string& app_name, bool muted);

    std::vector<AppAudioSession> list_apps();
    void set_change_callback(VolumeCallback cb);

    static std::string process_name_at_point(int px, int py);

private:
    bool ensure_master_endpoint();
    void notify_subscribers(float vol, bool muted);

    struct Impl;
    Impl* impl_ = nullptr;
};

} // namespace v3
