#pragma once
#include "core/types.h"
#include <algorithm>
#include <cmath>

namespace galpad {
enum class Slot : int { None = -1, Save, Load, Louder, Mute, Auto, Snip, Quieter, Replay };
inline bool CanLearn(Slot s) {
    return s == Slot::Save || s == Slot::Load || s == Slot::Auto || s == Slot::Replay;
}
enum class WheelOp { None, Run, Learn, Forget, ChoosePreset };
struct WheelFrame {
    bool visible = false;
    Slot slot = Slot::None;
    WheelOp op = WheelOp::None;
    float progress = 0;
    bool tick = false;
    bool bound = false;
    bool choosing = false;
    int step = 0;
};

class Wheel {
    bool held_ = false;
    bool consumed_ = false;
    bool choosing_ = false;
    uint64_t start_ = 0, selected_ = 0;
    Slot slot_ = Slot::None;

    Slot Direction(float x, float y) const {
        constexpr float step = 0.7853981634f;
        if (std::hypot(x,y) < (slot_ == Slot::None ? 0.54f : 0.36f)) return Slot::None;
        float angle = std::atan2(x,y) / step;
        // Resist jitter near the boundary between two sectors.
        if (slot_ != Slot::None && std::abs(std::remainder(angle - int(slot_), 8.f)) < .59f)
            return slot_;
        return Slot((int(std::round(angle)) + 8) % 8);
    }

public:
    bool Held() const { return held_; }
    WheelFrame Update(const PadState& pad, uint32_t pressed, uint64_t now) {
        WheelFrame f;
        if (pressed & PadBtn::LeftShoulder) {
            *this = {};
            held_ = true;
            start_ = now;
        }
        if (!held_) return f;
        held_ = (pad.buttons & PadBtn::LeftShoulder) != 0;
        if (consumed_ || (pad.buttons & (PadBtn::B | PadBtn::Back | PadBtn::Start))) {
            consumed_ = true;
            return f;
        }
        if (held_ && (pressed & (PadBtn::DpadLeft | PadBtn::DpadRight))) {
            choosing_ = true;
            f.step = (pressed & PadBtn::DpadRight) ? 1 : -1;
            f.tick = true;
        }
        if (choosing_) {
            f.choosing = true;
            f.visible = held_;
            if (!held_) f.op = WheelOp::ChoosePreset;
            return f;
        }
        if (now - start_ < 210) {
            if (!held_) { f.slot = Slot::Replay; f.op = WheelOp::Run; }
            return f;
        }
        f.visible = held_;
        Slot next = std::hypot(pad.right_x,pad.right_y) >= .35f ?
            Direction(pad.right_x,pad.right_y) : Direction(pad.left_x,pad.left_y);
        if (next != slot_) {
            selected_ = now;
            f.tick = next != Slot::None;
            slot_ = next;
        }
        f.slot = slot_;
        if (slot_ == Slot::None) return f;
        const int delay = slot_ == Slot::Save ? 600 : slot_ == Slot::Load ? 1000 : 0;
        f.progress = delay ? std::min(1.f, float(now - selected_) / delay) : 1.f;
        if (held_ && CanLearn(slot_) && (pressed & (PadBtn::X | PadBtn::Y))) {
            f.op = (pressed & PadBtn::X) ? WheelOp::Learn : WheelOp::Forget;
            consumed_ = true;
            f.visible = false;
        } else if (!held_ && f.progress >= 1.f) f.op = WheelOp::Run;
        return f;
    }
};
} // namespace galpad
