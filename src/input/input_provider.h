#pragma once

#include "core/types.h"
#include <cstdint>
#include <string>

namespace galpad {

// Abstract input provider interface.
// Future PowerA MI_01 vendor HID back-paddle support can implement or wrap this
// interface and OR ExtraBack1..4 bits into PadState::buttons without modifying
// mapping, matching, or UI code.
class IInputProvider {
public:
    virtual ~IInputProvider() = default;

    virtual bool Initialize() = 0;
    virtual PadState Poll(uint64_t now_ms) = 0;
    virtual void TriggerRumble(RumbleEvent event, uint64_t now_ms) = 0;
    virtual void StopRumble() = 0;
    virtual bool IsConnected() const = 0;
    virtual std::string DeviceSummaryUtf8() const = 0;
};

} // namespace galpad
