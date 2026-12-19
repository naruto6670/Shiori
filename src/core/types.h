#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace galpad {

enum class RunMode {
    Auto,
    ForceOn,
    ForceOff
};

enum class ScreenshotMode {
    ActiveMonitor,    // Capture only the monitor containing foreground window -> save PNG
    ActiveWindow,     // Capture only the foreground window -> save PNG
    SnippingTool,     // Win + Shift + S
    SilentFullscreen  // Win + PrtScn (Windows default, all monitors)
};

enum class BindingKind {
    None,
    Key,
    MouseLeft,
    MouseRight,
    MouseMiddle
};

struct ActionBinding {
    BindingKind kind = BindingKind::None;
    uint16_t vk = 0; // Valid when kind == BindingKind::Key

    bool operator==(const ActionBinding& o) const {
        return kind == o.kind && vk == o.vk;
    }
    bool operator!=(const ActionBinding& o) const {
        return !(*this == o);
    }
};

struct ProfilePreset {
    bool operator==(const ProfilePreset&) const = default;
    std::string name = "mouse_default";
    ActionBinding advance{};
    ActionBinding back{BindingKind::Key, 0x1B}; // VK_ESCAPE
    ActionBinding menu{BindingKind::MouseRight, 0};
    ActionBinding hide_ui{};
    ActionBinding skip_key{};
    ActionBinding auto_mode{};
    ActionBinding replay{};
    bool clean_shot = false;
    int hide_delay_ms = 350;
    ActionBinding quick_save{};
    ActionBinding quick_load{};
};

struct GameOverride {
    std::string target;            // Normalized exe name or full path
    std::string preset;            // Preset name
    double mouse_sensitivity = -1; // <= 0 means inherit global
    int turbo_interval_ms = -1;    // <= 0 means inherit global
};

struct ClientPoint { double x = 0, y = 0; };

struct AppConfig {
    std::map<std::string, std::string> game_presets;
    std::map<std::string, std::map<std::string, ClientPoint>> wheel_points;
    std::vector<std::string> whitelist_dirs;
    std::vector<std::string> whitelist_exes;
    std::string default_preset = "mouse_default";
    RunMode default_run_mode = RunMode::ForceOn;

    double mouse_sensitivity = 6.0;
    double mouse_curve = 2.6;
    double stick_deadzone = 0.18;
    double slow_multiplier = 0.25;

    int scroll_interval_ms = 140;
    int arrow_repeat_ms = 140;
    int turbo_initial_delay_ms = 260;
    int turbo_interval_ms = 120;
    int long_press_ms = 500;
    int chord_hold_ms = 350;

    ScreenshotMode screenshot_mode = ScreenshotMode::ActiveMonitor;
    std::string screenshot_dir = "D:\\jietu";
    bool rumble_enabled = true;
    bool rumble_advance = true;
    bool osd_enabled = true;

    std::map<std::string, GameOverride> game_overrides; // key = lowercase normalized target
    std::map<std::string, ProfilePreset> presets;
};

namespace PadBtn {
constexpr uint32_t DpadUp     = 1u << 0;
constexpr uint32_t DpadDown   = 1u << 1;
constexpr uint32_t DpadLeft   = 1u << 2;
constexpr uint32_t DpadRight  = 1u << 3;
constexpr uint32_t Start      = 1u << 4;
constexpr uint32_t Back       = 1u << 5;
constexpr uint32_t LeftThumb  = 1u << 6;
constexpr uint32_t RightThumb = 1u << 7;
constexpr uint32_t LeftShoulder  = 1u << 8;
constexpr uint32_t RightShoulder = 1u << 9;
constexpr uint32_t A = 1u << 12;
constexpr uint32_t B = 1u << 13;
constexpr uint32_t X = 1u << 14;
constexpr uint32_t Y = 1u << 15;
// Reserved extension bits for future PowerA MI_01 vendor HID back paddles
constexpr uint32_t ExtraBack1 = 1u << 16;
constexpr uint32_t ExtraBack2 = 1u << 17;
constexpr uint32_t ExtraBack3 = 1u << 18;
constexpr uint32_t ExtraBack4 = 1u << 19;
} // namespace PadBtn

struct PadState {
    bool connected = false;
    uint32_t buttons = 0;
    float left_x = 0.0f;  // [-1, 1]
    float left_y = 0.0f;  // [-1, 1], +1 = up
    float right_x = 0.0f; // [-1, 1]
    float right_y = 0.0f; // [-1, 1], +1 = up
    float left_trigger = 0.0f;  // [0, 1]
    float right_trigger = 0.0f; // [0, 1]
};

enum class OutputCommandType {
    KeyDown,
    KeyUp,
    KeyTap,
    MouseMove,
    MouseDown,
    MouseUp,
    MouseClick,
    MouseWheel,
    ScreenshotSilent,
    ScreenshotSnip,
    ScreenshotMonitor,
    ScreenshotWindow,
    ReleaseAll
};

struct OutputCommand {
    OutputCommandType type = OutputCommandType::ReleaseAll;
    uint16_t vk = 0;
    int dx = 0;
    int dy = 0;
    int wheel_delta = 0; // positive = up (WHEEL_DELTA = 120)
    BindingKind mouse_button = BindingKind::None;
};

enum class RumbleEvent {
    None,
    WheelTick,
    Advance,
    Click,
    QuickSave,
    QuickLoad,
    SkipOn,
    SkipOff,
    ForceModeSwitch,
    Screenshot,
    WhitelistAdded
};

struct MapperEvent {
    std::string osd_text_utf8; // empty = no OSD toast
    RumbleEvent rumble = RumbleEvent::None;
    bool clean_shot = false;
    bool run_mode_cycle_requested = false;
};

struct MatchResult {
    bool matched = false;
    bool active = false;
    std::string matched_by; // "exe", "dir", "force_on", "none"
    std::string preset_name;
    double mouse_sensitivity = 16.0;
    int turbo_interval_ms = 120;
};

inline const char* RunModeToString(RunMode mode) {
    switch (mode) {
    case RunMode::Auto: return "Auto";
    case RunMode::ForceOn: return "ForceOn";
    case RunMode::ForceOff: return "ForceOff";
    }
    return "Auto";
}

inline const char* RunModeDisplayUtf8(RunMode mode) {
    switch (mode) {
    case RunMode::Auto: return "自动避让";
    case RunMode::ForceOn: return "全程开启";
    case RunMode::ForceOff: return "已暂停";
    }
    return "全程开启";
}

} // namespace galpad
