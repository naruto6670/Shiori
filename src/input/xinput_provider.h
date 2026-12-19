#pragma once

#include "input/input_provider.h"
#include <windows.h>
#include <vector>

namespace galpad {

class XInputProvider final : public IInputProvider {
public:
    XInputProvider() = default;
    ~XInputProvider() override;

    bool Initialize() override;
    PadState Poll(uint64_t now_ms) override;
    void TriggerRumble(RumbleEvent event, uint64_t now_ms) override;
    void StopRumble() override;
    bool IsConnected() const override { return connected_; }
    std::string DeviceSummaryUtf8() const override;

private:
    struct RumbleStep {
        uint16_t left_motor = 0;
        uint16_t right_motor = 0;
        uint64_t duration_ms = 0;
    };

    void ApplyRumble(uint16_t left, uint16_t right);
    void TickRumble(uint64_t now_ms);

    HMODULE module_ = nullptr;
    void* fn_get_state_ = nullptr;
    void* fn_set_state_ = nullptr;

    int active_slot_ = -1;
    bool connected_ = false;
    uint64_t next_probe_ms_ = 0;

    std::vector<RumbleStep> rumble_queue_;
    uint64_t rumble_step_end_ms_ = 0;
    bool rumble_active_ = false;
};

} // namespace galpad
