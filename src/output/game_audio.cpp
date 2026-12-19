#include "output/game_audio.h"
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>

namespace galpad {
using Microsoft::WRL::ComPtr;
std::string ChangeGameAudio(DWORD pid, int delta) {
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioSessionManager2> manager;
    ComPtr<IAudioSessionEnumerator> sessions;
    int count = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices))) ||
        FAILED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)) ||
        FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(manager.GetAddressOf()))) ||
        FAILED(manager->GetSessionEnumerator(&sessions)) || FAILED(sessions->GetCount(&count)))
        return "无法访问音频设备";
    std::string result = "默认输出设备上未找到游戏音频";
    int mute = -1;
    for (int i=0; i<count; ++i) {
        ComPtr<IAudioSessionControl> control;
        ComPtr<IAudioSessionControl2> session;
        ComPtr<ISimpleAudioVolume> volume;
        DWORD owner = 0;
        if (FAILED(sessions->GetSession(i,&control)) || FAILED(control.As(&session)) ||
            session->GetProcessId(&owner)!=S_OK || owner!=pid || FAILED(control.As(&volume))) continue;
        if (delta) {
            float v = 0;
            if (FAILED(volume->GetMasterVolume(&v))) continue;
            v = std::clamp(v + delta*.01f, 0.f, 1.f);
            if (SUCCEEDED(volume->SetMasterVolume(v,nullptr)))
                result = "游戏音量  " + std::to_string(std::lround(v*100)) + "%";
        } else {
            BOOL current = FALSE;
            if (FAILED(volume->GetMute(&current))) continue;
            if (mute<0) mute = !current;
            if (SUCCEEDED(volume->SetMute(mute,nullptr)))
                result = mute ? "游戏已静音" : "已恢复游戏声音";
        }
    }
    return result;
}
}
