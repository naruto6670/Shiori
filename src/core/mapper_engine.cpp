#include "core/mapper_engine.h"

#include <algorithm>
#include <cmath>

namespace galpad {

namespace {
constexpr float kTriggerThreshold = 0.45f;
constexpr float kScrollStickThreshold = 0.55f;
constexpr int kWheelStep = 120;
} // namespace

void MapperEngine::EmitBindingDown(const ActionBinding& b, std::vector<OutputCommand>& out) {
    if (b.kind == BindingKind::None) return;
    OutputCommand cmd;
    if (b.kind == BindingKind::Key) {
        cmd.type = OutputCommandType::KeyDown;
        cmd.vk = b.vk;
    } else {
        cmd.type = OutputCommandType::MouseDown;
        cmd.mouse_button = b.kind;
    }
    out.push_back(cmd);
}

void MapperEngine::EmitBindingUp(const ActionBinding& b, std::vector<OutputCommand>& out) {
    if (b.kind == BindingKind::None) return;
    OutputCommand cmd;
    if (b.kind == BindingKind::Key) {
        cmd.type = OutputCommandType::KeyUp;
        cmd.vk = b.vk;
    } else {
        cmd.type = OutputCommandType::MouseUp;
        cmd.mouse_button = b.kind;
    }
    out.push_back(cmd);
}

void MapperEngine::EmitBindingTap(const ActionBinding& b, std::vector<OutputCommand>& out) {
    if (b.kind == BindingKind::None) return;
    OutputCommand cmd;
    if (b.kind == BindingKind::Key) {
        cmd.type = OutputCommandType::KeyTap;
        cmd.vk = b.vk;
    } else {
        cmd.type = OutputCommandType::MouseClick;
        cmd.mouse_button = b.kind;
    }
    out.push_back(cmd);
}

void MapperEngine::ReleaseAll(std::vector<OutputCommand>& out_commands) {
    if (skip_held_ && held_skip_binding_.kind != BindingKind::None) {
        EmitBindingUp(held_skip_binding_, out_commands);
    }
    CancelWheel();
    CancelQuickAction();
    menu_pending_ = false;
    skip_held_ = false;
    held_skip_binding_ = {};
    rem_x_ = 0.0;
    rem_y_ = 0.0;
    advance_held_ = false;
    scroll_dir_ = 0;
    arrow_x_ = 0;
    arrow_y_ = 0;
    shot_held_ = false;
    shot_long_fired_ = false;

    OutputCommand rel;
    rel.type = OutputCommandType::ReleaseAll;
    out_commands.push_back(rel);
}

bool MapperEngine::ProcessChord(uint32_t buttons, int chord_hold_ms, uint64_t now_ms,
                                MapperEvent& ev) {
    const bool back = (buttons & PadBtn::Back) != 0;
    const bool start = (buttons & PadBtn::Start) != 0;

    if (back && start) {
        if (!chord_holding_) {
            chord_holding_ = true;
            chord_fired_ = false;
            chord_start_ms_ = now_ms;
        } else if (!chord_fired_ && (now_ms - chord_start_ms_ >= static_cast<uint64_t>(chord_hold_ms))) {
            chord_fired_ = true;
            ev.run_mode_cycle_requested = true;
            ev.rumble = RumbleEvent::ForceModeSwitch;
            return true;
        }
    } else {
        chord_holding_ = false;
        chord_fired_ = false;
    }
    return false;
}

void MapperEngine::ProcessStickMouse(float x, float y, bool slow,
                                     const AppConfig& config,
                                     double effective_sensitivity,
                                     double dt_ms,
                                     std::vector<OutputCommand>& out) {
    double mag = std::hypot(static_cast<double>(x), static_cast<double>(y));
    double dz = std::clamp(config.stick_deadzone, 0.01, 0.90);
    if (mag <= dz) {
        rem_x_ = 0.0;
        rem_y_ = 0.0;
        return;
    }

    double clamped_mag = std::min(mag, 1.0);
    double normalized = (clamped_mag - dz) / (1.0 - dz);
    double curved = std::pow(normalized, std::max(1.0, config.mouse_curve));
    double dt_scale = std::clamp(dt_ms, 1.0, 50.0) / 8.0;
    double speed = curved * effective_sensitivity * dt_scale;
    if (slow) speed *= config.slow_multiplier;

    double dir_x = static_cast<double>(x) / mag;
    double dir_y = -static_cast<double>(y) / mag; // XInput +Y is up; screen +Y is down

    rem_x_ += dir_x * speed;
    rem_y_ += dir_y * speed;

    int dx = static_cast<int>(std::trunc(rem_x_));
    int dy = static_cast<int>(std::trunc(rem_y_));
    rem_x_ -= static_cast<double>(dx);
    rem_y_ -= static_cast<double>(dy);

    if (dx != 0 || dy != 0) {
        OutputCommand cmd;
        cmd.type = OutputCommandType::MouseMove;
        cmd.dx = dx;
        cmd.dy = dy;
        out.push_back(cmd);
    }
}

void MapperEngine::ProcessAdvanceTurbo(bool held, const ActionBinding& binding,
                                       int initial_delay_ms, int interval_ms,
                                       uint64_t now_ms, std::vector<OutputCommand>& out) {
    if (held) {
        if (!advance_held_) {
            advance_held_ = true;
            advance_press_ms_ = now_ms;
            advance_next_ms_ = now_ms + static_cast<uint64_t>(std::max(50, initial_delay_ms));
            EmitBindingTap(binding, out);
        } else if (now_ms >= advance_next_ms_) {
            EmitBindingTap(binding, out);
            advance_next_ms_ = now_ms + static_cast<uint64_t>(std::max(30, interval_ms));
        }
    } else {
        advance_held_ = false;
    }
}

void MapperEngine::ProcessScroll(int dir, int interval_ms, uint64_t now_ms,
                                 std::vector<OutputCommand>& out) {
    if (dir == 0) {
        scroll_dir_ = 0;
        return;
    }
    if (dir != scroll_dir_) {
        scroll_dir_ = dir;
        scroll_next_ms_ = now_ms + static_cast<uint64_t>(std::max(40, interval_ms));
        OutputCommand cmd;
        cmd.type = OutputCommandType::MouseWheel;
        cmd.wheel_delta = dir * kWheelStep;
        out.push_back(cmd);
    } else if (now_ms >= scroll_next_ms_) {
        scroll_next_ms_ = now_ms + static_cast<uint64_t>(std::max(40, interval_ms));
        OutputCommand cmd;
        cmd.type = OutputCommandType::MouseWheel;
        cmd.wheel_delta = dir * kWheelStep;
        out.push_back(cmd);
    }
}

void MapperEngine::ProcessArrowNav(int dir_x, int dir_y, int interval_ms, uint64_t now_ms,
                                   std::vector<OutputCommand>& out) {
    const uint64_t step_ms = static_cast<uint64_t>(std::max(50, interval_ms));
    const uint64_t init_ms = step_ms + 90;

    auto tap_vk = [&](uint16_t vk) {
        OutputCommand cmd;
        cmd.type = OutputCommandType::KeyTap;
        cmd.vk = vk;
        out.push_back(cmd);
    };

    if (dir_x == 0) {
        arrow_x_ = 0;
    } else if (dir_x != arrow_x_) {
        arrow_x_ = dir_x;
        arrow_next_x_ms_ = now_ms + init_ms;
        tap_vk(dir_x > 0 ? 0x27 /*VK_RIGHT*/ : 0x25 /*VK_LEFT*/);
    } else if (now_ms >= arrow_next_x_ms_) {
        arrow_next_x_ms_ = now_ms + step_ms;
        tap_vk(dir_x > 0 ? 0x27 /*VK_RIGHT*/ : 0x25 /*VK_LEFT*/);
    }

    if (dir_y == 0) {
        arrow_y_ = 0;
    } else if (dir_y != arrow_y_) {
        arrow_y_ = dir_y;
        arrow_next_y_ms_ = now_ms + init_ms;
        tap_vk(dir_y > 0 ? 0x26 /*VK_UP*/ : 0x28 /*VK_DOWN*/);
    } else if (now_ms >= arrow_next_y_ms_) {
        arrow_next_y_ms_ = now_ms + step_ms;
        tap_vk(dir_y > 0 ? 0x26 /*VK_UP*/ : 0x28 /*VK_DOWN*/);
    }
}

void MapperEngine::ProcessScreenshot(bool held, bool clean, const AppConfig& config, uint64_t now_ms,
                                     std::vector<OutputCommand>& out, MapperEvent& ev) {
    auto emit_short = [&]() {
        OutputCommand cmd;
        switch (config.screenshot_mode) {
        case ScreenshotMode::ActiveMonitor:
            cmd.type = OutputCommandType::ScreenshotMonitor;
            break;
        case ScreenshotMode::ActiveWindow:
            cmd.type = OutputCommandType::ScreenshotWindow;
            break;
        case ScreenshotMode::SnippingTool:
            cmd.type = OutputCommandType::ScreenshotSnip;
            ev.osd_text_utf8 = "框选截图 (Win+Shift+S)";
            break;
        case ScreenshotMode::SilentFullscreen:
            cmd.type = OutputCommandType::ScreenshotSilent;
            ev.osd_text_utf8 = "已截图 (Win+PrtScn)";
            break;
        }
        ev.rumble = RumbleEvent::Screenshot;
        out.push_back(cmd);
    };
    auto emit_long = [&]() {
        if (clean) {
            ev.clean_shot = true;
            return;
        }
        OutputCommand cmd;
        if (config.screenshot_mode == ScreenshotMode::SnippingTool) {
            cmd.type = OutputCommandType::ScreenshotMonitor;
        } else {
            cmd.type = OutputCommandType::ScreenshotSnip;
            ev.osd_text_utf8 = "框选截图 (Win+Shift+S)";
        }
        ev.rumble = RumbleEvent::Screenshot;
        out.push_back(cmd);
    };

    if (held) {
        if (!shot_held_) {
            shot_held_ = true;
            shot_long_fired_ = false;
            shot_press_ms_ = now_ms;
        } else if (!shot_long_fired_ &&
                   (now_ms - shot_press_ms_ >= static_cast<uint64_t>(std::max(250, config.long_press_ms)))) {
            shot_long_fired_ = true;
            emit_long();
        }
    } else if (shot_held_) {
        if (!shot_long_fired_) {
            emit_short();
        }
        shot_held_ = false;
        shot_long_fired_ = false;
    }
}

MapperOutput MapperEngine::Update(const PadState& state,
                                  const AppConfig& config,
                                  const ProfilePreset& preset,
                                  double effective_sensitivity,
                                  int effective_turbo_ms,
                                  bool active,
                                  uint64_t now_ms) {
    MapperOutput result;
    double dt_ms = (last_ms_ == 0 || now_ms < last_ms_) ? 8.0 : static_cast<double>(now_ms - last_ms_);
    last_ms_ = now_ms;

    if (!state.connected) {
        if (was_active_ || skip_held_) {
            ReleaseAll(result.commands);
        }
        was_active_ = false;
        prev_buttons_ = 0;
        chord_holding_ = false;
        chord_fired_ = false;
        return result;
    }

    const uint32_t btn = state.buttons;
    const uint32_t pressed = btn & ~prev_buttons_;
    const bool lt = state.left_trigger >= kTriggerThreshold;
    const bool rt = state.right_trigger >= kTriggerThreshold;

    // Global chord always works even when yielded/inactive (use raw buttons)
    ProcessChord(btn, config.chord_hold_ms, now_ms, result.event);

    if (!active || result.event.run_mode_cycle_requested) {
        if (was_active_ || skip_held_) {
            ReleaseAll(result.commands);
        }
        was_active_ = false;
        prev_buttons_ = btn;
        return result;
    }

    if (pressed & PadBtn::LeftShoulder) {
        ReleaseAll(result.commands);
    }
    if (wheel_.Held() || (pressed & PadBtn::LeftShoulder)) {
        result.wheel = wheel_.Update(state, pressed, now_ms);
        if (result.wheel.tick) result.event.rumble = RumbleEvent::WheelTick;
        wait_for_mouse_ = std::hypot(state.left_x, state.left_y) >= .35f;
        wait_for_center_ = std::hypot(state.right_x, state.right_y) >= .35f;
        was_active_ = true;
        prev_buttons_ = btn;
        return result;
    }
    if (std::hypot(state.right_x, state.right_y) < .35f) wait_for_center_ = false;

    // Wait for release so either ordering of Back+Start cancels the menu.
    if (pressed & PadBtn::Start) menu_pending_ = true;
    if (btn & PadBtn::Back) menu_pending_ = false;
    if (menu_pending_ && !(btn & PadBtn::Start)) {
        menu_pending_ = false;
        EmitBindingTap(preset.menu, result.commands);
    }

    if (skip_held_ && (!(btn & PadBtn::X) || held_skip_binding_ != preset.skip_key)) {
        EmitBindingUp(held_skip_binding_, result.commands);
        skip_held_ = false;
        held_skip_binding_ = {};
        result.event.rumble = RumbleEvent::SkipOff;
    }
    if ((pressed & PadBtn::X) && preset.skip_key.kind != BindingKind::None) {
        held_skip_binding_ = preset.skip_key;
        skip_held_ = true;
        EmitBindingDown(held_skip_binding_, result.commands);
        result.event.rumble = RumbleEvent::SkipOn;
    }

    // Require a fresh face-button press with Back already down or pressed together.
    // A cancelled hold cannot fire again until the face button is released.
    const bool back = (btn & PadBtn::Back) != 0;
    const uint32_t face = btn & (PadBtn::Y | PadBtn::B);
    if (!back || (face != PadBtn::Y && face != PadBtn::B) ||
        btn != (PadBtn::Back | face) || rt || lt || skip_held_) {
        CancelQuickAction();
    } else if (pressed & face) {
        quick_button_ = face;
        quick_start_ms_ = now_ms;
    }
    if (quick_button_) {
        const bool save = quick_button_ == PadBtn::Y;
        const auto& key = save ? preset.quick_save : preset.quick_load;
        if (key.kind != BindingKind::Key) {
            result.event.osd_text_utf8 = save ? "请先设置存档键" : "请先设置读档键";
            CancelQuickAction();
        } else if (now_ms - quick_start_ms_ >= (save ? 600u : 1000u)) {
            EmitBindingTap(key, result.commands);
            result.event.rumble = save ? RumbleEvent::QuickSave : RumbleEvent::QuickLoad;
            result.event.osd_text_utf8 = save ? "已触发存档快捷键" : "已触发读档快捷键";
            CancelQuickAction();
        }
    }

    if (!back && (pressed & PadBtn::B)) EmitBindingTap(preset.back, result.commands);
    if (!back && (pressed & PadBtn::Y)) EmitBindingTap(preset.hide_ui, result.commands);
    if (pressed & PadBtn::RightThumb) {
        result.wheel.slot = Slot::Auto;
        result.wheel.op = WheelOp::Run;
    }

    int scroll_dir = 0;
    if (!wait_for_center_) {
        if (state.right_y > kScrollStickThreshold) scroll_dir = 1;
        else if (state.right_y < -kScrollStickThreshold) scroll_dir = -1;
    }

    const int nav_ax = !!(btn & PadBtn::DpadRight) - !!(btn & PadBtn::DpadLeft);
    const int nav_ay = !!(btn & PadBtn::DpadUp) - !!(btn & PadBtn::DpadDown);
    ProcessArrowNav(nav_ax, nav_ay, config.arrow_repeat_ms, now_ms, result.commands);
    if (std::hypot(state.left_x, state.left_y) < .35f) wait_for_mouse_ = false;
    if (!wait_for_mouse_)
        ProcessStickMouse(state.left_x, state.left_y, lt, config, effective_sensitivity, dt_ms, result.commands);
    const ActionBinding click{BindingKind::MouseLeft, 0};
    const bool l3 = (pressed & PadBtn::LeftThumb) != 0;
    if (!rt) {
        if (l3) EmitBindingTap(click, result.commands);
        else if ((pressed & PadBtn::A) && preset.advance.kind != BindingKind::None) {
            EmitBindingTap(preset.advance, result.commands);
            if (config.rumble_advance && result.event.rumble == RumbleEvent::None)
                result.event.rumble = RumbleEvent::Advance;
        }
    }
    if (((rt && !advance_held_) || (!rt && l3)) && result.event.rumble == RumbleEvent::None)
        result.event.rumble = RumbleEvent::Click;
    ProcessAdvanceTurbo(rt, click, config.turbo_initial_delay_ms,
                        effective_turbo_ms, now_ms, result.commands);
    ProcessScroll(scroll_dir, config.scroll_interval_ms, now_ms, result.commands);
    ProcessScreenshot((btn & PadBtn::RightShoulder) != 0, preset.clean_shot, config, now_ms, result.commands, result.event);

    was_active_ = true;
    prev_buttons_ = btn;
    return result;
}

} // namespace galpad
