#include "wasapi_audio.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <psapi.h>

#include <algorithm>
#include <cctype>
#include <set>

namespace v3 {

static bool iequals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

static std::string wide_to_utf8(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return {};
    std::string out(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, -1, out.data(), len, nullptr, nullptr);
    return out;
}

static std::string resolve_process_name(DWORD pid) {
    if (pid == 0) return {};
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return {};

    wchar_t buf[MAX_PATH] = {};
    DWORD sz = MAX_PATH;
    std::string result;
    if (QueryFullProcessImageNameW(proc, 0, buf, &sz) && sz > 0) {
        std::wstring full(buf, sz);
        const size_t slash = full.find_last_of(L"\\/");
        std::wstring fname = (slash == std::wstring::npos) ? full : full.substr(slash + 1);
        const size_t dot = fname.find_last_of(L'.');
        if (dot != std::wstring::npos) {
            fname = fname.substr(0, dot);
        }
        result = wide_to_utf8(fname.c_str());
        if (!result.empty()) {
            result[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(result[0])));
        }
    }
    CloseHandle(proc);
    return result;
}

class EndpointVolumeCb final : public IAudioEndpointVolumeCallback {
public:
    explicit EndpointVolumeCb(std::function<void(float, bool)> fn) : fn_(std::move(fn)) {}

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --refs_;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IAudioEndpointVolumeCallback)) {
            *ppv = static_cast<IAudioEndpointVolumeCallback*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA pNotify) override {
        if (pNotify && fn_) {
            fn_(pNotify->fMasterVolume, pNotify->bMuted != FALSE);
        }
        return S_OK;
    }

private:
    ~EndpointVolumeCb() = default;
    std::atomic<ULONG> refs_{1};
    std::function<void(float, bool)> fn_;
};

class DeviceNotifyCb final : public IMMNotificationClient {
public:
    explicit DeviceNotifyCb(std::function<void()> on_default_changed)
        : on_default_changed_(std::move(on_default_changed)) {}

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --refs_;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *ppv = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eRender && (role == eConsole || role == eMultimedia) && on_default_changed_) {
            on_default_changed_();
        }
        return S_OK;
    }

private:
    ~DeviceNotifyCb() = default;
    std::atomic<ULONG> refs_{1};
    std::function<void()> on_default_changed_;
};

struct WasapiAudioController::Impl {
    std::mutex mu;
    bool com_initialized = false;
    IMMDeviceEnumerator* enumerator = nullptr;
    IAudioEndpointVolume* master_ep = nullptr;
    EndpointVolumeCb* vol_cb = nullptr;
    DeviceNotifyCb* dev_cb = nullptr;
    VolumeCallback external_cb;
    std::atomic<bool> rebind_needed{false};
};

WasapiAudioController::WasapiAudioController() : impl_(new Impl()) {}

WasapiAudioController::~WasapiAudioController() {
    shutdown();
    delete impl_;
}

bool WasapiAudioController::init() {
    std::lock_guard<std::mutex> lock(impl_->mu);
    if (impl_->enumerator) return true;

    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE) {
        impl_->com_initialized = SUCCEEDED(hr);
    }

    hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(&impl_->enumerator)
    );
    if (FAILED(hr) || !impl_->enumerator) {
        return false;
    }

    impl_->vol_cb = new EndpointVolumeCb([this](float v, bool m) {
        notify_subscribers(v, m);
    });
    impl_->dev_cb = new DeviceNotifyCb([this]() {
        impl_->rebind_needed.store(true);
    });
    impl_->enumerator->RegisterEndpointNotificationCallback(impl_->dev_cb);

    ensure_master_endpoint();
    return true;
}

void WasapiAudioController::shutdown() {
    if (!impl_) return;
    std::lock_guard<std::mutex> lock(impl_->mu);

    if (impl_->master_ep) {
        if (impl_->vol_cb) {
            impl_->master_ep->UnregisterControlChangeNotify(impl_->vol_cb);
        }
        impl_->master_ep->Release();
        impl_->master_ep = nullptr;
    }
    if (impl_->enumerator) {
        if (impl_->dev_cb) {
            impl_->enumerator->UnregisterEndpointNotificationCallback(impl_->dev_cb);
        }
        impl_->enumerator->Release();
        impl_->enumerator = nullptr;
    }
    if (impl_->vol_cb) {
        impl_->vol_cb->Release();
        impl_->vol_cb = nullptr;
    }
    if (impl_->dev_cb) {
        impl_->dev_cb->Release();
        impl_->dev_cb = nullptr;
    }
    if (impl_->com_initialized) {
        CoUninitialize();
        impl_->com_initialized = false;
    }
}

bool WasapiAudioController::ensure_master_endpoint() {
    if (!impl_->enumerator) return false;
    if (impl_->master_ep && !impl_->rebind_needed.load()) {
        return true;
    }
    impl_->rebind_needed.store(false);

    if (impl_->master_ep) {
        if (impl_->vol_cb) impl_->master_ep->UnregisterControlChangeNotify(impl_->vol_cb);
        impl_->master_ep->Release();
        impl_->master_ep = nullptr;
    }

    IMMDevice* dev = nullptr;
    if (FAILED(impl_->enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) || !dev) {
        return false;
    }
    HRESULT hr = dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&impl_->master_ep));
    dev->Release();
    if (FAILED(hr) || !impl_->master_ep) {
        impl_->master_ep = nullptr;
        return false;
    }
    if (impl_->vol_cb) {
        impl_->master_ep->RegisterControlChangeNotify(impl_->vol_cb);
    }
    return true;
}

void WasapiAudioController::set_change_callback(VolumeCallback cb) {
    std::lock_guard<std::mutex> lock(impl_->mu);
    impl_->external_cb = std::move(cb);
}

void WasapiAudioController::notify_subscribers(float vol, bool muted) {
    VolumeCallback copy;
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        copy = impl_->external_cb;
    }
    if (copy) copy(vol, muted);
}

static IAudioEndpointVolume* get_mic_endpoint(IMMDeviceEnumerator* enumerator) {
    if (!enumerator) return nullptr;
    IMMDevice* dev = nullptr;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &dev)) || !dev) {
        return nullptr;
    }
    IAudioEndpointVolume* ep = nullptr;
    dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&ep));
    dev->Release();
    return ep;
}

bool WasapiAudioController::get_volume(TargetKind kind, const std::string& app_name, float& out_vol) {
    if (kind == TargetKind::App) {
        auto apps = list_apps();
        for (const auto& a : apps) {
            if (iequals(a.id, app_name) || iequals(a.name, app_name)) {
                out_vol = a.volume;
                return true;
            }
        }
        return false;
    }

    std::lock_guard<std::mutex> lock(impl_->mu);
    if (!impl_->enumerator && !init()) return false;

    if (kind == TargetKind::Mic) {
        IAudioEndpointVolume* mic = get_mic_endpoint(impl_->enumerator);
        if (!mic) return false;
        HRESULT hr = mic->GetMasterVolumeLevelScalar(&out_vol);
        mic->Release();
        return SUCCEEDED(hr);
    }

    if (!ensure_master_endpoint()) return false;
    return SUCCEEDED(impl_->master_ep->GetMasterVolumeLevelScalar(&out_vol));
}

template <typename Fn>
static bool for_each_matching_app_session(IMMDeviceEnumerator* enumerator, const std::string& app_name, Fn&& fn) {
    if (!enumerator) return false;
    IMMDevice* dev = nullptr;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) || !dev) return false;

    IAudioSessionManager2* mgr = nullptr;
    HRESULT hr = dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&mgr));
    dev->Release();
    if (FAILED(hr) || !mgr) return false;

    IAudioSessionEnumerator* enum_s = nullptr;
    hr = mgr->GetSessionEnumerator(&enum_s);
    mgr->Release();
    if (FAILED(hr) || !enum_s) return false;

    int count = 0;
    enum_s->GetCount(&count);
    bool updated = false;
    for (int i = 0; i < count; ++i) {
        IAudioSessionControl* ctrl = nullptr;
        if (FAILED(enum_s->GetSession(i, &ctrl)) || !ctrl) continue;
        IAudioSessionControl2* ctrl2 = nullptr;
        if (SUCCEEDED(ctrl->QueryInterface(__uuidof(IAudioSessionControl2), reinterpret_cast<void**>(&ctrl2))) && ctrl2) {
            DWORD pid = 0;
            ctrl2->GetProcessId(&pid);
            ctrl2->Release();
            if (pid != 0 && iequals(resolve_process_name(pid), app_name)) {
                ISimpleAudioVolume* sv = nullptr;
                if (SUCCEEDED(ctrl->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(&sv))) && sv) {
                    if (fn(sv)) updated = true;
                    sv->Release();
                }
            }
        }
        ctrl->Release();
    }
    enum_s->Release();
    return updated;
}

bool WasapiAudioController::set_volume(TargetKind kind, const std::string& app_name, float level) {
    const float clamped = clamp_volume(level);
    std::lock_guard<std::mutex> lock(impl_->mu);
    if (!impl_->enumerator) return false;

    if (kind == TargetKind::App) {
        return for_each_matching_app_session(impl_->enumerator, app_name, [clamped](ISimpleAudioVolume* sv) {
            return SUCCEEDED(sv->SetMasterVolume(clamped, nullptr));
        });
    }

    if (kind == TargetKind::Mic) {
        IAudioEndpointVolume* mic = get_mic_endpoint(impl_->enumerator);
        if (!mic) return false;
        HRESULT hr = mic->SetMasterVolumeLevelScalar(clamped, nullptr);
        mic->Release();
        return SUCCEEDED(hr);
    }

    if (!ensure_master_endpoint()) return false;
    return SUCCEEDED(impl_->master_ep->SetMasterVolumeLevelScalar(clamped, nullptr));
}

bool WasapiAudioController::get_mute(TargetKind kind, const std::string& app_name, bool& out_muted) {
    if (kind == TargetKind::App) {
        auto apps = list_apps();
        for (const auto& a : apps) {
            if (iequals(a.id, app_name) || iequals(a.name, app_name)) {
                out_muted = a.muted;
                return true;
            }
        }
        return false;
    }

    std::lock_guard<std::mutex> lock(impl_->mu);
    if (!impl_->enumerator) return false;

    BOOL b = FALSE;
    if (kind == TargetKind::Mic) {
        IAudioEndpointVolume* mic = get_mic_endpoint(impl_->enumerator);
        if (!mic) return false;
        HRESULT hr = mic->GetMute(&b);
        mic->Release();
        out_muted = (b != FALSE);
        return SUCCEEDED(hr);
    }

    if (!ensure_master_endpoint()) return false;
    HRESULT hr = impl_->master_ep->GetMute(&b);
    out_muted = (b != FALSE);
    return SUCCEEDED(hr);
}

bool WasapiAudioController::set_mute(TargetKind kind, const std::string& app_name, bool muted) {
    const BOOL b = muted ? TRUE : FALSE;
    std::lock_guard<std::mutex> lock(impl_->mu);
    if (!impl_->enumerator) return false;

    if (kind == TargetKind::App) {
        return for_each_matching_app_session(impl_->enumerator, app_name, [b](ISimpleAudioVolume* sv) {
            return SUCCEEDED(sv->SetMute(b, nullptr));
        });
    }

    if (kind == TargetKind::Mic) {
        IAudioEndpointVolume* mic = get_mic_endpoint(impl_->enumerator);
        if (!mic) return false;
        HRESULT hr = mic->SetMute(b, nullptr);
        mic->Release();
        return SUCCEEDED(hr);
    }

    if (!ensure_master_endpoint()) return false;
    return SUCCEEDED(impl_->master_ep->SetMute(b, nullptr));
}

std::vector<AppAudioSession> WasapiAudioController::list_apps() {
    std::vector<AppAudioSession> result;
    std::lock_guard<std::mutex> lock(impl_->mu);
    if (!impl_->enumerator) return result;

    IMMDevice* dev = nullptr;
    if (FAILED(impl_->enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) || !dev) return result;
    IAudioSessionManager2* mgr = nullptr;
    if (FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&mgr))) || !mgr) {
        dev->Release();
        return result;
    }
    dev->Release();

    IAudioSessionEnumerator* enum_s = nullptr;
    if (FAILED(mgr->GetSessionEnumerator(&enum_s)) || !enum_s) {
        mgr->Release();
        return result;
    }

    int count = 0;
    enum_s->GetCount(&count);
    std::set<std::string> seen;

    for (int i = 0; i < count; ++i) {
        IAudioSessionControl* ctrl = nullptr;
        if (FAILED(enum_s->GetSession(i, &ctrl)) || !ctrl) continue;

        IAudioSessionControl2* ctrl2 = nullptr;
        if (SUCCEEDED(ctrl->QueryInterface(__uuidof(IAudioSessionControl2), reinterpret_cast<void**>(&ctrl2))) && ctrl2) {
            DWORD pid = 0;
            ctrl2->GetProcessId(&pid);
            ctrl2->Release();
            if (pid != 0) {
                std::string name = resolve_process_name(pid);
                if (!name.empty()) {
                    std::string lower = name;
                    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (seen.insert(lower).second) {
                        ISimpleAudioVolume* sv = nullptr;
                        if (SUCCEEDED(ctrl->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(&sv))) && sv) {
                            float vol = 1.0f;
                            BOOL muted = FALSE;
                            sv->GetMasterVolume(&vol);
                            sv->GetMute(&muted);
                            sv->Release();
                            result.push_back({name, name, vol, muted != FALSE});
                        }
                    }
                }
            }
        }
        ctrl->Release();
    }

    enum_s->Release();
    mgr->Release();
    return result;
}

std::string WasapiAudioController::process_name_at_point(int px, int py) {
    HWND hwnd = WindowFromPoint(POINT{px, py});
    if (!hwnd) return {};
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    return resolve_process_name(pid);
}

} // namespace v3
