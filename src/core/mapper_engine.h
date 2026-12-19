#pragma once

#include "core/types.h"
#include "core/wheel.h"
#include <cstdint>
#include <vector>

namespace galpad {

struct MapperOutput {
    std::vector<OutputCommand> commands;
    MapperEvent event;
    WheelFrame wheel;
};

class MapperEngine {
public:
    MapperEngine() = default;

    void CancelWheel() { wheel_ = {}; }
    void CancelQuickAction() { quick_button_ = 0; }
    bool IsSkipHeld() const { return skip_held_; }

    // Call whenever focus yields, controller disconnects, run mode becomes ForceOff, or app exits.
    void ReleaseAll(std::vector<OutputCommand>& out_commands);

    // Evaluates one frame. Note: chord (Back+Start) is always processed even when active == false.
    MapperOutput Update(const PadState& state,
                        const AppConfig& config,
                        const ProfilePreset& preset,
                        double effective_sensitivity,
                        int effective_turbo_ms,
                        bool active,
                        uint64_t now_ms);

private:
    void EmitBindingDown(const ActionBinding& b, std::vector<OutputCommand>& out);
    void EmitBindingUp(const ActionBinding& b, std::vector<OutputCommand>& out);
    void EmitBindingTap(const ActionBinding& b, std::vector<OutputCommand>& out);
    void ProcessStickMouse(float x, float y, bool slow,
                           const AppConfig& config,
                           double effective_sensitivity,
                           double dt_ms,
                           std::vector<OutputCommand>& out);
    void ProcessAdvanceTurbo(bool held, const ActionBinding& binding,
                             int initial_delay_ms, int interval_ms,
                             uint64_t now_ms, std::vector<OutputCommand>& out);
    void ProcessScroll(int dir, int interval_ms, uint64_t now_ms,
                       std::vector<OutputCommand>& out);
    void ProcessArrowNav(int dir_x, int dir_y, int interval_ms, uint64_t now_ms,
                         std::vector<OutputCommand>& out);
    void ProcessScreenshot(bool held, bool clean, const AppConfig& config, uint64_t now_ms,
                           std::vector<OutputCommand>& out, MapperEvent& ev);
    bool ProcessChord(uint32_t buttons, int chord_hold_ms, uint64_t now_ms,
                      MapperEvent& ev);

    Wheel wheel_;
    bool wait_for_center_ = false;
    bool wait_for_mouse_ = false;
    bool was_active_ = false;
    uint32_t prev_buttons_ = 0;
    uint64_t last_ms_ = 0;

    uint32_t quick_button_ = 0;
    uint64_t quick_start_ms_ = 0;
    bool menu_pending_ = false;
    bool skip_held_ = false;
    ActionBinding held_skip_binding_{};

    // Mouse sub-pixel accumulators
    double rem_x_ = 0.0;
    double rem_y_ = 0.0;

    // Turbo advance state
    bool advance_held_ = false;
    uint64_t advance_press_ms_ = 0;
    uint64_t advance_next_ms_ = 0;

    // Scroll repeat state
    int scroll_dir_ = 0;
    uint64_t scroll_next_ms_ = 0;

    // Arrow-key navigation repeat state
    int arrow_x_ = 0;
    int arrow_y_ = 0;
    uint64_t arrow_next_x_ms_ = 0;
    uint64_t arrow_next_y_ms_ = 0;

    // Screenshot long/short press state
    bool shot_held_ = false;
    bool shot_long_fired_ = false;
    uint64_t shot_press_ms_ = 0;

    // Back+Start chord state
    bool chord_holding_ = false;
    bool chord_fired_ = false;
    uint64_t chord_start_ms_ = 0;
};

} // namespace galpad
