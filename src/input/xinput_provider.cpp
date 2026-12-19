#include "input/xinput_provider.h"

#include <xinput.h>
#include <algorithm>
#include <string>

namespace galpad {
namespace {
using FnXInputGetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using FnXInputSetState = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);

float NormalizeStick(SHORT raw) {
    if (raw >= 0) {
        return std::min(1.0f, static_cast<float>(raw) / 32767.0f);
    }
    return std::max(-1.0f, static_cast<float>(raw) / 32768.0f);
}
} // namespace

XInputProvider::~XInputProvider() {
    StopRumble();
    if (module_) {
        FreeLibrary(module_);
        module_ = nullptr;
    }
}

bool XInputProvider::Initialize() {
    if (module_) return true;
    const wchar_t* dlls[] = {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"};
    for (const wchar_t* name : dlls) {
        module_ = LoadLibraryW(name);
        if (module_) break;
    }
    if (!module_) return false;
    fn_get_state_ = reinterpret_cast<void*>(GetProcAddress(module_, "XInputGetState"));
    fn_set_state_ = reinterpret_cast<void*>(GetProcAddress(module_, "XInputSetState"));
    return fn_get_state_ != nullptr && fn_set_state_ != nullptr;
}

PadState XInputProvider::Poll(uint64_t now_ms) {
    PadState out;
    if (!fn_get_state_) return out;
    auto get_state = reinterpret_cast<FnXInputGetState>(fn_get_state_);

    if (active_slot_ < 0) {
        if (now_ms < next_probe_ms_) return out;
        next_probe_ms_ = now_ms + 500;
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
            XINPUT_STATE st{};
            if (get_state(slot, &st) == ERROR_SUCCESS) {
                active_slot_ = static_cast<int>(slot);
                connected_ = true;
                break;
            }
        }
        if (active_slot_ < 0) {
            connected_ = false;
            return out;
        }
    }

    XINPUT_STATE st{};
    DWORD res = get_state(static_cast<DWORD>(active_slot_), &st);
    if (res != ERROR_SUCCESS) {
        connected_ = false;
        active_slot_ = -1;
        rumble_queue_.clear();
        rumble_active_ = false;
        next_probe_ms_ = now_ms + 500;
        return out;
    }

    connected_ = true;
    out.connected = true;
    out.buttons = static_cast<uint32_t>(st.Gamepad.wButtons);
    out.left_x = NormalizeStick(st.Gamepad.sThumbLX);
    out.left_y = NormalizeStick(st.Gamepad.sThumbLY);
    out.right_x = NormalizeStick(st.Gamepad.sThumbRX);
    out.right_y = NormalizeStick(st.Gamepad.sThumbRY);
    out.left_trigger = static_cast<float>(st.Gamepad.bLeftTrigger) / 255.0f;
    out.right_trigger = static_cast<float>(st.Gamepad.bRightTrigger) / 255.0f;

    TickRumble(now_ms);
    return out;
}

void XInputProvider::ApplyRumble(uint16_t left, uint16_t right) {
    if (!fn_set_state_ || active_slot_ < 0) return;
    auto set_state = reinterpret_cast<FnXInputSetState>(fn_set_state_);
    XINPUT_VIBRATION vib{};
    vib.wLeftMotorSpeed = left;
    vib.wRightMotorSpeed = right;
    set_state(static_cast<DWORD>(active_slot_), &vib);
}

void XInputProvider::StopRumble() {
    rumble_queue_.clear();
    if (rumble_active_) {
        ApplyRumble(0, 0);
        rumble_active_ = false;
    }
}

void XInputProvider::TriggerRumble(RumbleEvent event, uint64_t now_ms) {
    if (!connected_ || event == RumbleEvent::None) return;
    rumble_queue_.clear();
    switch (event) {
    case RumbleEvent::WheelTick:
        rumble_queue_.push_back({16000, 32000, 48});
        break;
    case RumbleEvent::Advance:
        rumble_queue_.push_back({32000, 46000, 85});
        break;
    case RumbleEvent::Click:
        rumble_queue_.push_back({40000, 55000, 105});
        break;
    case RumbleEvent::QuickSave:
        rumble_queue_.push_back({56000, 62000, 180});
        break;
    case RumbleEvent::QuickLoad:
        rumble_queue_.push_back({54000, 61000, 145});
        rumble_queue_.push_back({0, 0, 120});
        rumble_queue_.push_back({54000, 61000, 145});
        break;
    case RumbleEvent::SkipOn:
        rumble_queue_.push_back({48000, 58000, 150});
        break;
    case RumbleEvent::SkipOff:
        rumble_queue_.push_back({36000, 50000, 100});
        rumble_queue_.push_back({0, 0, 100});
        rumble_queue_.push_back({36000, 50000, 100});
        break;
    case RumbleEvent::ForceModeSwitch:
        rumble_queue_.push_back({54000, 54000, 180});
        break;
    case RumbleEvent::Screenshot:
        rumble_queue_.push_back({42000, 56000, 125});
        break;
    case RumbleEvent::WhitelistAdded:
        rumble_queue_.push_back({38000, 49000, 110});
        rumble_queue_.push_back({0, 0, 50});
        rumble_queue_.push_back({48000, 55000, 140});
        break;
    case RumbleEvent::None:
        break;
    }
    rumble_step_end_ms_ = now_ms;
    TickRumble(now_ms);
}

void XInputProvider::TickRumble(uint64_t now_ms) {
    if (!rumble_active_ && rumble_queue_.empty()) return;
    if (rumble_active_ && now_ms < rumble_step_end_ms_) return;

    if (!rumble_queue_.empty()) {
        RumbleStep step = rumble_queue_.front();
        rumble_queue_.erase(rumble_queue_.begin());
        ApplyRumble(step.left_motor, step.right_motor);
        rumble_step_end_ms_ = now_ms + step.duration_ms;
        rumble_active_ = true;
    } else {
        ApplyRumble(0, 0);
        rumble_active_ = false;
    }
}

std::string XInputProvider::DeviceSummaryUtf8() const {
    if (!connected_ || active_slot_ < 0) return "未连接手柄";
    return "XInput 槽位 " + std::to_string(active_slot_ + 1);
}

} // namespace galpad
