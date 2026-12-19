#include "config/presets.h"
#include "config/simple_json.h"
#include "core/mapper_engine.h"
#include "core/matcher.h"

#include <windows.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

using namespace galpad;

static int g_passed = 0;

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            std::cerr << "FAIL at line " << __LINE__ << ": " << #expr << "\n";     \
            return 1;                                                               \
        }                                                                           \
    } while (0)

static bool HasCommand(const std::vector<OutputCommand>& cmds, OutputCommandType t) {
    for (const auto& c : cmds) {
        if (c.type == t) return true;
    }
    return false;
}

static int CountCommand(const std::vector<OutputCommand>& cmds, OutputCommandType t) {
    int n = 0;
    for (const auto& c : cmds) {
        if (c.type == t) ++n;
    }
    return n;
}

static int TestMatcher() {
    CHECK(NormalizePathLower("D:/Gal//Sub/Game.EXE") == "d:\\gal\\sub\\game.exe");
    CHECK(ExtractExeNameLower("D:/Gal/MyGame.EXE") == "mygame.exe");

    CHECK(IsPathUnderDirectory("D:\\Gal\\Foo\\game.exe", "d:/gal"));
    CHECK(IsPathUnderDirectory("D:\\Gal\\game.exe", "D:\\Gal\\"));
    CHECK(!IsPathUnderDirectory("D:\\Galgame\\game.exe", "D:\\Gal"));
    CHECK(!IsPathUnderDirectory("D:\\Gal", "D:\\Gal"));

    AppConfig cfg = MakeDefaultConfig();
    cfg.whitelist_dirs = {"D:\\Gal", "E:\\\xE6\xB8\xB8\xE6\x88\x8F"};
    cfg.whitelist_exes = {"special.exe"};
    GameOverride ov;
    ov.target = "renpy_game.exe";
    ov.preset = "renpy";
    ov.mouse_sensitivity = 22.0;
    ov.turbo_interval_ms = 90;
    cfg.game_overrides["renpy_game.exe"] = ov;

    auto m1 = MatchTargetWindow(cfg, RunMode::Auto, "D:\\Gal\\TitleA\\renpy_game.exe");
    CHECK(m1.matched && m1.active);
    CHECK(m1.preset_name == "renpy");
    CHECK(std::fabs(m1.mouse_sensitivity - 22.0) < 1e-6);
    CHECK(m1.turbo_interval_ms == 90);

    auto m2 = MatchTargetWindow(cfg, RunMode::Auto, "C:\\Games\\Cyberpunk.exe");
    CHECK(!m2.matched && !m2.active);

    auto m3 = MatchTargetWindow(cfg, RunMode::ForceOn, "C:\\Games\\Cyberpunk.exe");
    CHECK(!m3.matched && m3.active);

    auto m4 = MatchTargetWindow(cfg, RunMode::ForceOff, "D:\\Gal\\TitleA\\renpy_game.exe");
    CHECK(m4.matched && !m4.active);

    auto m5 = MatchTargetWindow(cfg, RunMode::Auto, "F:\\Temp\\Special.EXE");
    CHECK(m5.matched && m5.active && m5.matched_by == "exe");

    ++g_passed;
    return 0;
}

static int TestConfigRoundTrip() {
    AppConfig cfg = MakeDefaultConfig();
    cfg.whitelist_dirs.push_back("E:\\\xE4\xB8\xAD\xE6\x96\x87\xE7\x9B\xAE\xE5\xBD\x95\\VN");
    cfg.whitelist_exes.push_back("MyVN.exe");
    cfg.default_preset = "renpy";
    cfg.default_run_mode = RunMode::ForceOn;
    cfg.arrow_repeat_ms = 110;
    cfg.mouse_sensitivity = 19.5;
    cfg.stick_deadzone = 0.20;
    cfg.turbo_interval_ms = 85;
    cfg.screenshot_mode = ScreenshotMode::SnippingTool;
    cfg.screenshot_dir = "D:\\jietu";
    cfg.rumble_enabled = false;
    cfg.rumble_advance = false;
    cfg.osd_enabled = true;

    GameOverride ov;
    ov.target = "MyVN.exe";
    ov.preset = "keyboard_enter";
    ov.mouse_sensitivity = 12.0;
    cfg.game_overrides["myvn.exe"] = ov;

    cfg.presets["renpy"].menu = ParseActionBinding("f2");
    cfg.presets["renpy"].quick_save = ParseActionBinding("F5");
    cfg.presets["renpy"].quick_load = ParseActionBinding("F9");
    cfg.wheel_points["test.exe"]["auto"] = {.125,.75};
    cfg.presets.at("renpy").clean_shot = true;
    cfg.presets.at("renpy").hide_delay_ms = 475;
    std::string text = SerializeConfig(cfg);
    AppConfig parsed;
    std::string err;
    CHECK(DeserializeConfig(text, parsed, err));
    CHECK(parsed.presets.at("renpy").quick_save.vk == VK_F5);
    CHECK(parsed.presets.at("renpy").quick_load.vk == VK_F9);
    CHECK(ParseActionBinding("F5+X").kind == BindingKind::None);
    CHECK(parsed.wheel_points.at("test.exe").at("auto").y == .75);
    CHECK(parsed.presets.at("renpy").clean_shot && parsed.presets.at("renpy").hide_delay_ms == 475);
    CHECK(parsed.default_preset == "renpy");
    CHECK(parsed.default_run_mode == RunMode::ForceOn);
    CHECK(parsed.presets.at("renpy").menu == ParseActionBinding("f2"));
    CHECK(parsed.arrow_repeat_ms == 110);
    CHECK(std::fabs(parsed.mouse_sensitivity - 19.5) < 1e-4);
    CHECK(parsed.turbo_interval_ms == 85);
    CHECK(parsed.screenshot_mode == ScreenshotMode::SnippingTool);
    CHECK(parsed.screenshot_dir == "D:\\jietu");
    CHECK(!parsed.rumble_enabled);
    CHECK(!parsed.rumble_advance);
    CHECK(parsed.whitelist_dirs.size() == 3);
    CHECK(parsed.whitelist_dirs[2] == "E:\\\xE4\xB8\xAD\xE6\x96\x87\xE7\x9B\xAE\xE5\xBD\x95\\VN");
    CHECK(parsed.game_overrides.count("myvn.exe") == 1);
    CHECK(parsed.game_overrides["myvn.exe"].preset == "keyboard_enter");

    // Invalid JSON must fail cleanly
    JsonValue bad;
    CHECK(!ParseJson("{bad json", bad, err));

    ++g_passed;
    return 0;
}

static int TestMapperSkipHoldAndRelease() {
    AppConfig cfg = MakeDefaultConfig();
    const ProfilePreset& preset = cfg.presets["mouse_default"];
    MapperEngine engine;
    PadState pad;
    pad.connected = true;

    // Initial idle tick
    auto o0 = engine.Update(pad, cfg, preset, 16.0, 120, true, 100);
    CHECK(o0.commands.empty());

    // Press X -> hold skip (KeyDown Ctrl)
    pad.buttons = PadBtn::X;
    auto o1 = engine.Update(pad, cfg, preset, 16.0, 120, true, 110);
    CHECK(engine.IsSkipHeld());
    CHECK(HasCommand(o1.commands, OutputCommandType::KeyDown));
    CHECK(o1.event.rumble == RumbleEvent::SkipOn);

    CHECK(engine.Update(pad, cfg, preset, 16.0, 120, true, 111).commands.empty());
    pad.buttons = 0;
    auto up = engine.Update(pad, cfg, preset, 16.0, 120, true, 112);
    CHECK(HasCommand(up.commands, OutputCommandType::KeyUp));
    CHECK(!engine.IsSkipHeld());
    pad.buttons = PadBtn::X;
    engine.Update(pad, cfg, preset, 16.0, 120, true, 115);
    // Yield / focus loss -> must release Ctrl!
    pad.buttons = 0;
    auto o2 = engine.Update(pad, cfg, preset, 16.0, 120, false, 120);
    CHECK(!engine.IsSkipHeld());
    CHECK(HasCommand(o2.commands, OutputCommandType::KeyUp));
    CHECK(HasCommand(o2.commands, OutputCommandType::ReleaseAll));

    // Hold X again and disconnect -> must also release Ctrl!
    auto o3 = engine.Update(pad, cfg, preset, 16.0, 120, true, 130);
    (void)o3;
    pad.buttons = PadBtn::X;
    engine.Update(pad, cfg, preset, 16.0, 120, true, 140);
    CHECK(engine.IsSkipHeld());
    pad.connected = false;
    auto o4 = engine.Update(pad, cfg, preset, 16.0, 120, true, 150);
    CHECK(!engine.IsSkipHeld());
    CHECK(HasCommand(o4.commands, OutputCommandType::KeyUp));

    ++g_passed;
    return 0;
}

static int TestMapperTurboAndScreenshot() {
    AppConfig cfg = MakeDefaultConfig();
    cfg.turbo_initial_delay_ms = 200;
    cfg.turbo_interval_ms = 100;
    cfg.long_press_ms = 500;
    const ProfilePreset& preset = cfg.presets["mouse_default"];
    MapperEngine engine;
    PadState pad;
    pad.connected = true;

    pad.buttons = PadBtn::A;
    auto tap = engine.Update(pad, cfg, preset, 16.0, 100, true, 100);
    CHECK(CountCommand(tap.commands, OutputCommandType::MouseClick) == 1);
    CHECK(engine.Update(pad, cfg, preset, 16.0, 100, true, 800).commands.empty());
    pad.buttons = 0;
    pad.right_trigger = 1.0f;
    auto t0 = engine.Update(pad, cfg, preset, 16.0, 100, true, 1000);
    CHECK(CountCommand(t0.commands, OutputCommandType::MouseClick) == 1);

    auto t1 = engine.Update(pad, cfg, preset, 16.0, 100, true, 1150);
    CHECK(CountCommand(t1.commands, OutputCommandType::MouseClick) == 0);

    auto t2 = engine.Update(pad, cfg, preset, 16.0, 100, true, 1205);
    CHECK(CountCommand(t2.commands, OutputCommandType::MouseClick) == 1);

    auto t3 = engine.Update(pad, cfg, preset, 16.0, 100, true, 1310);
    CHECK(CountCommand(t3.commands, OutputCommandType::MouseClick) == 1);

    pad.right_trigger = 0.0f;
    // Short press RB -> default ActiveMonitor (single-screen PNG capture) on release
    pad.buttons = PadBtn::RightShoulder;
    auto s0 = engine.Update(pad, cfg, preset, 16.0, 100, true, 2000);
    CHECK(!HasCommand(s0.commands, OutputCommandType::ScreenshotMonitor));
    pad.buttons = 0;
    auto s1 = engine.Update(pad, cfg, preset, 16.0, 100, true, 2150);
    CHECK(HasCommand(s1.commands, OutputCommandType::ScreenshotMonitor));
    CHECK(!HasCommand(s1.commands, OutputCommandType::ScreenshotSnip));

    // Long press RB -> SnippingTool (Win+Shift+S) while held, NO short press on release
    pad.buttons = PadBtn::RightShoulder;
    engine.Update(pad, cfg, preset, 16.0, 100, true, 3000);
    auto s2 = engine.Update(pad, cfg, preset, 16.0, 100, true, 3510);
    CHECK(HasCommand(s2.commands, OutputCommandType::ScreenshotSnip));
    pad.buttons = 0;
    auto s3 = engine.Update(pad, cfg, preset, 16.0, 100, true, 3600);
    CHECK(!HasCommand(s3.commands, OutputCommandType::ScreenshotMonitor));
    CHECK(!HasCommand(s3.commands, OutputCommandType::ScreenshotSnip));

    ++g_passed;
    return 0;
}

static int TestBackAndPauseChord() {
    AppConfig cfg = MakeDefaultConfig();
    cfg.chord_hold_ms = 350;
    const ProfilePreset& preset = cfg.presets["mouse_default"];
    MapperEngine engine;
    PadState pad;
    pad.connected = true;

    pad.buttons = PadBtn::LeftShoulder;
    auto lb0 = engine.Update(pad, cfg, preset, 16.0, 120, true, 50);
    CHECK(!HasCommand(lb0.commands, OutputCommandType::MouseWheel));
    pad.buttons = 0;
    engine.Update(pad, cfg, preset, 16.0, 120, true, 70);

    pad.buttons = PadBtn::Back;
    engine.Update(pad, cfg, preset, 16.0, 120, true, 100);
    pad.buttons = 0;
    auto m1 = engine.Update(pad, cfg, preset, 16.0, 120, true, 120);
    CHECK(m1.commands.empty());
    CHECK(!m1.event.run_mode_cycle_requested);
    pad.buttons = PadBtn::LeftShoulder;
    auto after = engine.Update(pad, cfg, preset, 16.0, 120, true, 150);
    CHECK(!HasCommand(after.commands, OutputCommandType::MouseWheel));
    CHECK(!HasCommand(after.commands, OutputCommandType::MouseClick));

    pad.buttons = PadBtn::Back | PadBtn::Start;
    engine.Update(pad, cfg, preset, 16.0, 120, true, 1000);
    auto c1 = engine.Update(pad, cfg, preset, 16.0, 120, true, 1360);
    CHECK(c1.event.run_mode_cycle_requested);

    pad.buttons = 0;
    auto c2 = engine.Update(pad, cfg, preset, 16.0, 120, true, 1400);
    CHECK(!c2.event.run_mode_cycle_requested);
    CHECK(c2.commands.empty());

    ++g_passed;
    return 0;
}

static int TestStickDeadzoneAndSubpixel() {
    AppConfig cfg = MakeDefaultConfig();
    cfg.stick_deadzone = 0.2;
    cfg.mouse_sensitivity = 10.0;
    cfg.mouse_curve = 2.0;
    cfg.slow_multiplier = 0.35;
    const ProfilePreset& preset = cfg.presets["mouse_default"];
    MapperEngine engine;
    PadState pad;
    pad.connected = true;

    // Inside deadzone -> zero movement
    pad.left_x = 0.15f;
    pad.left_y = 0.0f;
    auto z = engine.Update(pad, cfg, preset, 10.0, 120, true, 100);
    CHECK(!HasCommand(z.commands, OutputCommandType::MouseMove));

    // Gentle push slightly above deadzone with slow modifier accumulates sub-pixel movement
    pad.left_x = 0.35f;
    pad.left_trigger = 1.0f;
    int total_dx = 0;
    for (int i = 0; i < 30; ++i) {
        auto out = engine.Update(pad, cfg, preset, 10.0, 120, true, 108 + i * 8);
        for (const auto& cmd : out.commands) {
            if (cmd.type == OutputCommandType::MouseMove) total_dx += cmd.dx;
        }
    }
    CHECK(total_dx > 0);

    // Pushing stick UP (+Y) produces negative screen dy
    pad.left_x = 0.0f;
    pad.left_y = 0.9f;
    pad.left_trigger = 0.0f;
    auto up = engine.Update(pad, cfg, preset, 10.0, 120, true, 1000);
    bool saw_neg_dy = false;
    for (const auto& cmd : up.commands) {
        if (cmd.type == OutputCommandType::MouseMove && cmd.dy < 0) saw_neg_dy = true;
    }
    CHECK(saw_neg_dy);

    ++g_passed;
    return 0;
}

static int TestMenuAndBack() {
    auto cfg = MakeDefaultConfig();
    auto& preset = cfg.presets.at("keyboard_nav");
    MapperEngine engine;
    PadState pad;
    pad.connected = true;
    uint64_t now = 0;
    auto tick = [&](uint32_t buttons, bool active = true) {
        pad.buttons = buttons;
        return engine.Update(pad, cfg, preset, 6.0, 120, active, now += 20).commands;
    };
    auto back = tick(PadBtn::B);
    CHECK(back.size() == 1 && back[0].type == OutputCommandType::KeyTap && back[0].vk == VK_ESCAPE);
    CHECK(tick(PadBtn::Start).empty());
    auto menu = tick(0);
    CHECK(menu.size() == 1 && menu[0].type == OutputCommandType::MouseClick && menu[0].mouse_button == BindingKind::MouseRight);
    CHECK(tick(PadBtn::Start).empty());
    CHECK(tick(PadBtn::Start | PadBtn::Back).empty());
    CHECK(tick(PadBtn::Start).empty());
    CHECK(tick(0).empty());
    tick(PadBtn::Start);
    tick(PadBtn::Start, false);
    CHECK(tick(0).empty());
    ++g_passed;
    return 0;
}

static int TestDpadAndMouse() {
    AppConfig cfg = MakeDefaultConfig();
    cfg.arrow_repeat_ms = 120;
    cfg.stick_deadzone = 0.18;
    const ProfilePreset& preset = cfg.presets["keyboard_nav"];
    MapperEngine engine;

    PadState pad;
    pad.connected = true;

    pad.buttons = PadBtn::DpadUp;
    auto a0 = engine.Update(pad, cfg, preset, 6.0, 120, true, 100);
    CHECK(a0.commands.size() == 1);
    CHECK(a0.commands[0].type == OutputCommandType::KeyTap && a0.commands[0].vk == VK_UP);

    // Repeat after init delay (120 + 90 = 210ms)
    pad.left_x = 1.0f;
    auto a1 = engine.Update(pad, cfg, preset, 6.0, 120, true, 320);
    CHECK(a1.commands.size() == 2);
    CHECK(HasCommand(a1.commands, OutputCommandType::MouseMove));
    CHECK(a1.commands[0].type == OutputCommandType::KeyTap && a1.commands[0].vk == VK_UP);

    pad.buttons = 0;
    pad.left_trigger = 1.0f;
    pad.left_y = 0.0f;
    pad.left_x = 0.9f;
    auto m0 = engine.Update(pad, cfg, preset, 6.0, 120, true, 340);
    CHECK(HasCommand(m0.commands, OutputCommandType::MouseMove));
    CHECK(!HasCommand(m0.commands, OutputCommandType::KeyTap));


    ++g_passed;
    return 0;
}

static int TestClickAndQuickActions() {
    auto cfg = MakeDefaultConfig();
    auto& preset = cfg.presets.at("keyboard_nav");
    MapperEngine engine;
    PadState pad;
    pad.connected = true;
    uint64_t now = 100;
    auto tick = [&](uint32_t buttons, int elapsed = 10) {
        pad.buttons = buttons;
        return engine.Update(pad, cfg, preset, 6.0, 120, true, now += elapsed);
    };
    auto a = tick(PadBtn::A);
    CHECK(a.commands.size() == 1 && a.commands[0].vk == VK_RETURN);
    CHECK(a.event.rumble == RumbleEvent::Advance);
    CHECK(tick(PadBtn::A, 500).event.rumble == RumbleEvent::None);
    tick(0);
    cfg.rumble_advance = false;
    auto silent = tick(PadBtn::A);
    CHECK(silent.commands.size() == 1 && silent.event.rumble == RumbleEvent::None);
    auto l3 = tick(PadBtn::LeftThumb);
    CHECK(l3.commands.size() == 1 && l3.commands[0].mouse_button == BindingKind::MouseLeft);
    CHECK(l3.event.rumble == RumbleEvent::Click);
    CHECK(tick(PadBtn::LeftThumb, 900).commands.empty());
    pad.right_trigger = 1.0f;
    auto rt = tick(0);
    CHECK(rt.commands.size() == 1 && rt.commands[0].mouse_button == BindingKind::MouseLeft);
    CHECK(rt.event.rumble == RumbleEvent::Click);
    auto repeat = tick(0, 300);
    CHECK(repeat.commands.size() == 1 && repeat.commands[0].mouse_button == BindingKind::MouseLeft);
    CHECK(repeat.event.rumble == RumbleEvent::None);
    pad.right_trigger = 0;
    const auto save = PadBtn::Back | PadBtn::Y;
    const auto load = PadBtn::Back | PadBtn::B;
    CHECK(tick(save).commands.empty());
    CHECK(tick(save, 2000).commands.empty());
    tick(0);
    preset.quick_save = ParseActionBinding("F5");
    preset.quick_load = ParseActionBinding("F9");
    CHECK(tick(save).commands.empty());
    CHECK(tick(save, 599).commands.empty());
    auto qs = tick(save, 1);
    CHECK(qs.commands.size() == 1 && qs.commands[0].vk == VK_F5);
    CHECK(qs.event.rumble == RumbleEvent::QuickSave);
    CHECK(tick(save, 2000).commands.empty());
    CHECK(tick(0).commands.empty());
    CHECK(tick(load).commands.empty());
    CHECK(tick(load, 999).commands.empty());
    CHECK(tick(0).commands.empty());
    tick(load);
    engine.CancelQuickAction();
    CHECK(tick(load, 1500).commands.empty());
    tick(0);
    tick(load);
    auto ql = tick(load, 1000);
    CHECK(ql.commands.size() == 1 && ql.commands[0].vk == VK_F9);
    CHECK(ql.event.rumble == RumbleEvent::QuickLoad);
    ++g_passed;
    return 0;
}

static int TestWheelAndMacro() {
    auto cfg = MakeDefaultConfig();
    auto& preset = cfg.presets.at("keyboard_nav");
    MapperEngine engine;
    PadState pad;
    pad.connected = true;
    uint64_t now = 0;
    auto tick = [&](uint32_t buttons, int dt = 16) {
        pad.buttons = buttons;
        return engine.Update(pad,cfg,preset,6,120,true,now+=dt);
    };
    const auto lb = PadBtn::LeftShoulder;
    tick(lb);
    auto quick = tick(0,100);
    CHECK(quick.wheel.slot == Slot::Replay && quick.wheel.op == WheelOp::Run);
    for(int i=0;i<8;i++) {
        tick(lb);
        pad.right_x = std::sin(i*.78539816f);
        pad.right_y = std::cos(i*.78539816f);
        auto show = tick(lb,250);
        CHECK(show.wheel.visible && show.wheel.slot == Slot(i));
        CHECK(show.commands.empty());
        auto run = tick(0,1100);
        CHECK(run.wheel.op == WheelOp::Run && run.wheel.slot == Slot(i));
        CHECK(tick(0).commands.empty());
    }
    pad.right_x = 0;
    pad.right_y = 1;
    tick(lb);
    tick(lb,230);
    CHECK(tick(0,400).wheel.op == WheelOp::None);
    tick(lb);
    tick(lb,230);
    auto learn = tick(lb|PadBtn::X);
    CHECK(learn.wheel.op == WheelOp::Learn && learn.commands.empty());
    CHECK(tick(0).wheel.op == WheelOp::None);
    tick(lb);
    tick(lb,230);
    pad.right_y = 0;
    CHECK(tick(0).wheel.op == WheelOp::None);
    pad.right_y = 1;
    CHECK(HasCommand(tick(0).commands,OutputCommandType::MouseWheel));
    pad.right_y = 0;
    pad.left_x = -1;
    pad.left_y = 1;
    tick(lb);
    CHECK(tick(lb,250).wheel.slot == Slot::Replay);
    CHECK(tick(lb|PadBtn::X).wheel.op == WheelOp::Learn);
    CHECK(tick(0).wheel.op == WheelOp::None);
    CHECK(tick(0).commands.empty());
    pad.left_x = pad.left_y = 0;
    CHECK(tick(PadBtn::RightThumb).wheel.slot == Slot::Auto);
    preset.clean_shot = true;
    tick(PadBtn::RightShoulder);
    auto shot = tick(PadBtn::RightShoulder,510);
    CHECK(shot.event.clean_shot && shot.commands.empty());
    CHECK(!tick(PadBtn::RightShoulder,600).event.clean_shot);
    CHECK(tick(0).commands.empty());
    ++g_passed;
    return 0;
}

static int TestPresetSwitch() {
    auto cfg = MakeDefaultConfig();
    auto ids = PresetIds(cfg);
    CHECK(ids.size() == 5);
    CHECK(cfg.presets.at("mouse_space").advance.kind == BindingKind::MouseLeft);
    CHECK(cfg.presets.at("middle_hide").hide_ui.kind == BindingKind::MouseMiddle);
    CHECK(Describe("renpy",cfg.presets.at("renpy")).primary.find("空格") != std::string::npos);
    cfg.presets.at("keyboard_enter").quick_save = ParseActionBinding("F2");
    CHECK(PresetIds(cfg).size() == 6);
    const std::string game = R"(d:\a\game.exe)";
    cfg.game_overrides["game.exe"].preset = "renpy";
    cfg.game_overrides["game.exe"].mouse_sensitivity = 9;
    cfg.presets.at("middle_hide").replay = ParseActionBinding("f3");
    cfg.game_presets[game] = "middle_hide";
    AppConfig loaded;
    std::string err;
    CHECK(DeserializeConfig(SerializeConfig(cfg),loaded,err));
    auto match = MatchTargetWindow(loaded,RunMode::ForceOn,"D:/A/Game.exe");
    CHECK(loaded.presets.at("middle_hide").replay.vk == VK_F3);
    CHECK(match.preset_name == "middle_hide" && match.mouse_sensitivity == 9);
    CHECK(MatchTargetWindow(loaded,RunMode::ForceOn,"D:/B/Game.exe").preset_name == "renpy");
    loaded.game_presets.erase(game);
    CHECK(MatchTargetWindow(loaded,RunMode::ForceOn,game).preset_name == "renpy");
    MapperEngine engine;
    PadState pad;
    pad.connected = true;
    uint64_t now = 0;
    auto tick = [&](uint32_t b) {
        pad.buttons = b;
        return engine.Update(pad,cfg,cfg.presets.at("keyboard_nav"),6,120,true,now+=16);
    };
    const auto lb = PadBtn::LeftShoulder;
    tick(lb);
    auto first = tick(lb|PadBtn::DpadRight);
    CHECK(first.wheel.choosing && first.wheel.step==1 && first.commands.empty());
    CHECK(tick(lb|PadBtn::DpadRight).wheel.step==0);
    CHECK(tick(lb).wheel.choosing);
    CHECK(tick(0).wheel.op==WheelOp::ChoosePreset);
    CHECK(tick(lb|PadBtn::DpadLeft).wheel.step==-1);
    CHECK(!tick(lb|PadBtn::B).wheel.visible);
    CHECK(tick(0).wheel.op==WheelOp::None);
    ++g_passed;
    return 0;
}

int main() {
    if (TestPresetSwitch() != 0) return 1;
    if (TestWheelAndMacro() != 0) return 1;
    if (TestClickAndQuickActions() != 0) return 1;
    if (TestMatcher() != 0) return 1;
    if (TestConfigRoundTrip() != 0) return 1;
    if (TestMapperSkipHoldAndRelease() != 0) return 1;
    if (TestMapperTurboAndScreenshot() != 0) return 1;
    if (TestBackAndPauseChord() != 0) return 1;
    if (TestStickDeadzoneAndSubpixel() != 0) return 1;
    if (TestMenuAndBack() != 0) return 1;
    if (TestDpadAndMouse() != 0) return 1;

    std::cout << "All " << g_passed << " GalPad core test suites PASSED.\n";
    return 0;
}
