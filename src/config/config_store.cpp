#include "config/config_store.h"
#include "config/simple_json.h"
#include "core/matcher.h"

#include <windows.h>
#include <algorithm>
#include <cstdio>

namespace galpad {

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring wide(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), needed);
    return wide;
}

std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string utf8(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), needed, nullptr, nullptr);
    return utf8;
}

namespace {
std::string ToLowerAscii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

double ClampDouble(double v, double lo, double hi) {
    return std::max(lo, std::min(hi, v));
}

int ClampInt(int v, int lo, int hi) {
    return std::max(lo, std::min(hi, v));
}
} // namespace

ActionBinding ParseActionBinding(const std::string& raw) {
    std::string t = ToLowerAscii(raw);
    if (t.empty() || t == "none") return {BindingKind::None, 0};
    if (t == "mouse_left" || t == "lmb") return {BindingKind::MouseLeft, 0};
    if (t == "mouse_right" || t == "rmb") return {BindingKind::MouseRight, 0};
    if (t == "mouse_middle" || t == "mmb") return {BindingKind::MouseMiddle, 0};
    if (t == "enter" || t == "return") return {BindingKind::Key, VK_RETURN};
    if (t == "space") return {BindingKind::Key, VK_SPACE};
    if (t == "esc" || t == "escape") return {BindingKind::Key, VK_ESCAPE};
    if (t == "ctrl" || t == "control" || t == "lctrl") return {BindingKind::Key, VK_LCONTROL};
    if (t == "shift" || t == "lshift") return {BindingKind::Key, VK_LSHIFT};
    if (t == "alt" || t == "lalt") return {BindingKind::Key, VK_LMENU};
    if (t == "tab") return {BindingKind::Key, VK_TAB};
    if (t == "backspace") return {BindingKind::Key, VK_BACK};
    if (t == "pgup" || t == "pageup") return {BindingKind::Key, VK_PRIOR};
    if (t == "pgdn" || t == "pagedown") return {BindingKind::Key, VK_NEXT};
    if (t == "up") return {BindingKind::Key, VK_UP};
    if (t == "down") return {BindingKind::Key, VK_DOWN};
    if (t == "left") return {BindingKind::Key, VK_LEFT};
    if (t == "right") return {BindingKind::Key, VK_RIGHT};
    if (t.size() == 1 && ((t[0] >= 'a' && t[0] <= 'z') || (t[0] >= '0' && t[0] <= '9'))) {
        char ch = t[0];
        uint16_t vk = (ch >= 'a' && ch <= 'z') ? static_cast<uint16_t>('A' + (ch - 'a')) : static_cast<uint16_t>(ch);
        return {BindingKind::Key, vk};
    }
    if (t.size() >= 2 && t.size() <= 3 && t[0] == 'f' &&
        t.find_first_not_of("0123456789", 1) == std::string::npos) {
        int fnum = std::atoi(t.c_str() + 1);
        if (fnum >= 1 && fnum <= 12) {
            return {BindingKind::Key, static_cast<uint16_t>(VK_F1 + fnum - 1)};
        }
    }
    return {BindingKind::None, 0};
}

std::string ActionBindingToString(const ActionBinding& binding) {
    switch (binding.kind) {
    case BindingKind::None: return "none";
    case BindingKind::MouseLeft: return "mouse_left";
    case BindingKind::MouseRight: return "mouse_right";
    case BindingKind::MouseMiddle: return "mouse_middle";
    case BindingKind::Key:
        switch (binding.vk) {
        case VK_RETURN: return "enter";
        case VK_SPACE: return "space";
        case VK_ESCAPE: return "esc";
        case VK_LCONTROL:
        case VK_CONTROL: return "ctrl";
        case VK_LSHIFT:
        case VK_SHIFT: return "shift";
        case VK_LMENU:
        case VK_MENU: return "alt";
        case VK_TAB: return "tab";
        case VK_BACK: return "backspace";
        case VK_PRIOR: return "pgup";
        case VK_NEXT: return "pgdn";
        case VK_UP: return "up";
        case VK_DOWN: return "down";
        case VK_LEFT: return "left";
        case VK_RIGHT: return "right";
        default:
            if (binding.vk >= 'A' && binding.vk <= 'Z') {
                return std::string(1, static_cast<char>('a' + (binding.vk - 'A')));
            }
            if (binding.vk >= '0' && binding.vk <= '9') {
                return std::string(1, static_cast<char>(binding.vk));
            }
            if (binding.vk >= VK_F1 && binding.vk <= VK_F12) {
                return "f" + std::to_string(binding.vk - VK_F1 + 1);
            }
            return "none";
        }
    }
    return "none";
}

static void EnsureDefaultPresets(AppConfig& cfg) {
    if (cfg.presets.find("mouse_default") == cfg.presets.end()) {
        ProfilePreset p;
        p.name = "mouse_default";
        p.advance = {BindingKind::MouseLeft, 0};
        p.hide_ui = {BindingKind::MouseRight, 0};
        p.menu = {BindingKind::Key, VK_ESCAPE};
        p.skip_key = {BindingKind::Key, VK_LCONTROL};
        p.auto_mode = {BindingKind::MouseMiddle, 0};
        cfg.presets[p.name] = p;
    }
    if (!cfg.presets.contains("mouse_space")) {
        ProfilePreset p;
        p.name = "mouse_space";
        p.advance = {BindingKind::MouseLeft, 0};
        p.hide_ui = {BindingKind::Key, VK_SPACE};
        p.skip_key = {BindingKind::Key, VK_LCONTROL};
        p.auto_mode = {BindingKind::Key, 'A'};
        cfg.presets[p.name] = p;
    }
    if (!cfg.presets.contains("middle_hide")) {
        ProfilePreset p;
        p.name = "middle_hide";
        p.advance = {BindingKind::MouseLeft, 0};
        p.hide_ui = {BindingKind::MouseMiddle, 0};
        p.back = {BindingKind::MouseRight, 0};
        p.menu = {BindingKind::Key, VK_ESCAPE};
        p.skip_key = {BindingKind::Key, VK_LCONTROL};
        p.auto_mode = {BindingKind::Key, 'A'};
        cfg.presets[p.name] = p;
    }
    if (cfg.presets.find("keyboard_enter") == cfg.presets.end()) {
        ProfilePreset p;
        p.name = "keyboard_enter";
        p.advance = {BindingKind::Key, VK_RETURN};
        p.hide_ui = {BindingKind::Key, VK_SPACE};
        p.skip_key = {BindingKind::Key, VK_LCONTROL};
        p.auto_mode = {BindingKind::Key, 'A'};
        cfg.presets[p.name] = p;
    }
    if (cfg.presets.find("renpy") == cfg.presets.end()) {
        ProfilePreset p;
        p.name = "renpy";
        p.advance = {BindingKind::Key, VK_SPACE};
        p.hide_ui = {BindingKind::Key, 'H'};
        p.skip_key = {BindingKind::Key, VK_LCONTROL};
        p.auto_mode = {BindingKind::Key, 'A'};
        cfg.presets[p.name] = p;
    }
    if (cfg.presets.find("keyboard_nav") == cfg.presets.end()) {
        ProfilePreset p;
        p.name = "keyboard_nav";
        p.advance = {BindingKind::Key, VK_RETURN};
        p.hide_ui = {BindingKind::Key, VK_SPACE};
        p.skip_key = {BindingKind::Key, VK_LCONTROL};
        p.auto_mode = {BindingKind::Key, 'A'};
        cfg.presets[p.name] = p;
    }
}

static const char* ScreenshotModeToString(ScreenshotMode m) {
    switch (m) {
    case ScreenshotMode::ActiveMonitor: return "active_monitor";
    case ScreenshotMode::ActiveWindow: return "active_window";
    case ScreenshotMode::SnippingTool: return "snipping_tool";
    case ScreenshotMode::SilentFullscreen: return "silent_fullscreen";
    }
    return "active_monitor";
}

AppConfig MakeDefaultConfig() {
    AppConfig cfg;
    cfg.whitelist_dirs = {"D:\\Galgame", "E:\\Galgame"};
    cfg.default_preset = "keyboard_nav";
    cfg.screenshot_mode = ScreenshotMode::ActiveMonitor;
    cfg.screenshot_dir = "D:\\jietu";
    EnsureDefaultPresets(cfg);
    return cfg;
}

std::string SerializeConfig(const AppConfig& config) {
    JsonValue root = JsonValue::MakeObject();

    JsonValue choices = JsonValue::MakeObject();
    for (const auto& [exe,id] : config.game_presets)
        choices.Set(exe, JsonValue::MakeString(id));
    root.Set("game_presets",std::move(choices));
    JsonValue points = JsonValue::MakeObject();
    for (const auto& [exe, slots] : config.wheel_points) {
        JsonValue game = JsonValue::MakeObject();
        for (const auto& [name, pt] : slots) {
            JsonValue pair = JsonValue::MakeArray();
            pair.Push(JsonValue::MakeNumber(pt.x));
            pair.Push(JsonValue::MakeNumber(pt.y));
            game.Set(name, std::move(pair));
        }
        points.Set(exe, std::move(game));
    }
    root.Set("wheel_points", std::move(points));

    JsonValue dirs = JsonValue::MakeArray();
    for (const auto& d : config.whitelist_dirs) dirs.Push(JsonValue::MakeString(d));
    root.Set("whitelist_dirs", std::move(dirs));

    JsonValue exes = JsonValue::MakeArray();
    for (const auto& e : config.whitelist_exes) exes.Push(JsonValue::MakeString(e));
    root.Set("whitelist_exes", std::move(exes));

    root.Set("default_preset", JsonValue::MakeString(config.default_preset));
    root.Set("default_run_mode", JsonValue::MakeString(RunModeToString(config.default_run_mode)));

    root.Set("mouse_sensitivity", JsonValue::MakeNumber(config.mouse_sensitivity));
    root.Set("mouse_curve", JsonValue::MakeNumber(config.mouse_curve));
    root.Set("stick_deadzone", JsonValue::MakeNumber(config.stick_deadzone));
    root.Set("slow_multiplier", JsonValue::MakeNumber(config.slow_multiplier));

    root.Set("scroll_interval_ms", JsonValue::MakeNumber(config.scroll_interval_ms));
    root.Set("arrow_repeat_ms", JsonValue::MakeNumber(config.arrow_repeat_ms));
    root.Set("turbo_initial_delay_ms", JsonValue::MakeNumber(config.turbo_initial_delay_ms));
    root.Set("turbo_interval_ms", JsonValue::MakeNumber(config.turbo_interval_ms));
    root.Set("long_press_ms", JsonValue::MakeNumber(config.long_press_ms));
    root.Set("chord_hold_ms", JsonValue::MakeNumber(config.chord_hold_ms));

    root.Set("screenshot_mode", JsonValue::MakeString(ScreenshotModeToString(config.screenshot_mode)));
    root.Set("screenshot_dir", JsonValue::MakeString(config.screenshot_dir));
    root.Set("rumble_advance", JsonValue::MakeBool(config.rumble_advance));
    root.Set("rumble_enabled", JsonValue::MakeBool(config.rumble_enabled));
    root.Set("osd_enabled", JsonValue::MakeBool(config.osd_enabled));

    JsonValue overrides = JsonValue::MakeObject();
    for (const auto& [k, ov] : config.game_overrides) {
        JsonValue o = JsonValue::MakeObject();
        o.Set("preset", JsonValue::MakeString(ov.preset));
        if (ov.mouse_sensitivity > 0) o.Set("mouse_sensitivity", JsonValue::MakeNumber(ov.mouse_sensitivity));
        if (ov.turbo_interval_ms > 0) o.Set("turbo_interval_ms", JsonValue::MakeNumber(ov.turbo_interval_ms));
        overrides.Set(ov.target.empty() ? k : ov.target, std::move(o));
    }
    root.Set("game_overrides", std::move(overrides));

    JsonValue presets = JsonValue::MakeObject();
    for (const auto& [k, p] : config.presets) {
        JsonValue po = JsonValue::MakeObject();
        po.Set("name", JsonValue::MakeString(p.name.empty() ? k : p.name));
        po.Set("advance", JsonValue::MakeString(ActionBindingToString(p.advance)));
        po.Set("back", JsonValue::MakeString(ActionBindingToString(p.back)));
        po.Set("menu", JsonValue::MakeString(ActionBindingToString(p.menu)));
        po.Set("hide_ui", JsonValue::MakeString(ActionBindingToString(p.hide_ui)));
        po.Set("skip_key", JsonValue::MakeString(ActionBindingToString(p.skip_key)));
        po.Set("clean_shot", JsonValue::MakeBool(p.clean_shot));
        po.Set("hide_delay_ms", JsonValue::MakeNumber(p.hide_delay_ms));
        po.Set("quick_save", JsonValue::MakeString(ActionBindingToString(p.quick_save)));
        po.Set("quick_load", JsonValue::MakeString(ActionBindingToString(p.quick_load)));
        po.Set("replay", JsonValue::MakeString(ActionBindingToString(p.replay)));
        po.Set("auto_mode", JsonValue::MakeString(ActionBindingToString(p.auto_mode)));
        presets.Set(k, std::move(po));
    }
    root.Set("presets", std::move(presets));

    return DumpJson(root, 2);
}

bool DeserializeConfig(const std::string& json_text, AppConfig& out, std::string& error) {
    JsonValue root;
    if (!ParseJson(json_text, root, error)) return false;
    if (!root.IsObject()) {
        error = "Root JSON value must be an object";
        return false;
    }

    AppConfig cfg = MakeDefaultConfig();
    if (auto* choices = root.Find("game_presets"); choices && choices->IsObject()) {
        for (const auto& [exe,id] : choices->AsObject())
            if (!exe.empty() && id.IsString()) cfg.game_presets[NormalizePathLower(exe)] = id.AsString();
    }
    if (auto* points = root.Find("wheel_points"); points && points->IsObject()) {
        for (const auto& [exe, game] : points->AsObject()) {
            for (const auto& [name, pair] : game.AsObject()) {
                const auto& xy = pair.AsArray();
                if (xy.size() != 2) continue;
                double x = xy[0].AsNumber(-1), y = xy[1].AsNumber(-1);
                if (x >= 0 && x <= 1 && y >= 0 && y <= 1)
                    cfg.wheel_points[NormalizePathLower(exe)][name] = {x,y};
            }
        }
    }
    if (auto* v = root.Find("whitelist_dirs"); v && v->IsArray()) {
        cfg.whitelist_dirs.clear();
        for (const auto& item : v->AsArray()) {
            if (item.IsString() && !item.AsString().empty()) cfg.whitelist_dirs.push_back(item.AsString());
        }
    }
    if (auto* v = root.Find("whitelist_exes"); v && v->IsArray()) {
        cfg.whitelist_exes.clear();
        for (const auto& item : v->AsArray()) {
            if (item.IsString() && !item.AsString().empty()) cfg.whitelist_exes.push_back(item.AsString());
        }
    }
    if (auto* v = root.Find("default_preset"); v && v->IsString() && !v->AsString().empty()) {
        cfg.default_preset = v->AsString();
    }
    if (auto* v = root.Find("default_run_mode"); v && v->IsString()) {
        std::string rm = ToLowerAscii(v->AsString());
        if (rm == "auto") cfg.default_run_mode = RunMode::Auto;
        else if (rm == "forceoff" || rm == "off" || rm == "paused") cfg.default_run_mode = RunMode::ForceOff;
        else cfg.default_run_mode = RunMode::ForceOn;
    }
    if (auto* v = root.Find("mouse_sensitivity"); v && v->IsNumber()) {
        cfg.mouse_sensitivity = ClampDouble(v->AsNumber(), 0.5, 40.0);
    }
    if (auto* v = root.Find("mouse_curve"); v && v->IsNumber()) {
        cfg.mouse_curve = ClampDouble(v->AsNumber(), 1.0, 4.0);
    }
    if (auto* v = root.Find("stick_deadzone"); v && v->IsNumber()) {
        cfg.stick_deadzone = ClampDouble(v->AsNumber(), 0.02, 0.45);
    }
    if (auto* v = root.Find("slow_multiplier"); v && v->IsNumber()) {
        cfg.slow_multiplier = ClampDouble(v->AsNumber(), 0.08, 1.0);
    }
    if (auto* v = root.Find("scroll_interval_ms"); v && v->IsNumber()) {
        cfg.scroll_interval_ms = ClampInt(v->AsInt(), 40, 1000);
    }
    if (auto* v = root.Find("arrow_repeat_ms"); v && v->IsNumber()) {
        cfg.arrow_repeat_ms = ClampInt(v->AsInt(), 50, 800);
    }
    if (auto* v = root.Find("turbo_initial_delay_ms"); v && v->IsNumber()) {
        cfg.turbo_initial_delay_ms = ClampInt(v->AsInt(), 50, 1500);
    }
    if (auto* v = root.Find("turbo_interval_ms"); v && v->IsNumber()) {
        cfg.turbo_interval_ms = ClampInt(v->AsInt(), 30, 1000);
    }
    if (auto* v = root.Find("long_press_ms"); v && v->IsNumber()) {
        cfg.long_press_ms = ClampInt(v->AsInt(), 250, 2000);
    }
    if (auto* v = root.Find("chord_hold_ms"); v && v->IsNumber()) {
        cfg.chord_hold_ms = ClampInt(v->AsInt(), 150, 1500);
    }
    if (auto* v = root.Find("screenshot_mode"); v && v->IsString()) {
        std::string sm = ToLowerAscii(v->AsString());
        if (sm == "active_window" || sm == "window") cfg.screenshot_mode = ScreenshotMode::ActiveWindow;
        else if (sm == "snipping_tool" || sm == "snip") cfg.screenshot_mode = ScreenshotMode::SnippingTool;
        else if (sm == "silent_fullscreen" || sm == "all_monitors") cfg.screenshot_mode = ScreenshotMode::SilentFullscreen;
        else cfg.screenshot_mode = ScreenshotMode::ActiveMonitor;
    }
    if (auto* v = root.Find("screenshot_dir"); v && v->IsString() && !v->AsString().empty()) {
        cfg.screenshot_dir = v->AsString();
    }
    if (auto* v = root.Find("rumble_advance"); v && v->IsBool()) {
        cfg.rumble_advance = v->AsBool();
    }
    if (auto* v = root.Find("rumble_enabled"); v && v->IsBool()) {
        cfg.rumble_enabled = v->AsBool();
    }
    if (auto* v = root.Find("osd_enabled"); v && v->IsBool()) {
        cfg.osd_enabled = v->AsBool();
    }
    if (auto* v = root.Find("presets"); v && v->IsObject()) {
        for (const auto& [name, val] : v->AsObject()) {
            if (!val.IsObject()) continue;
            ProfilePreset p;
            p.name = name;
            if (auto* pv = val.Find("name"); pv && pv->IsString()) p.name = pv->AsString();
            if (auto* pv = val.Find("advance"); pv && pv->IsString()) p.advance = ParseActionBinding(pv->AsString());
            // Migrate custom B bindings from older combined presets.
            if (auto* pv = val.Find("back"); pv && pv->IsString()) p.back = ParseActionBinding(pv->AsString());
            else if (auto* old = val.Find("menu_back"); old && old->IsString()) {
                auto legacy = ParseActionBinding(old->AsString());
                if (name != "mouse_default" || legacy.kind != BindingKind::MouseRight) p.back = legacy;
            }
            if (auto* pv = val.Find("menu"); pv && pv->IsString()) p.menu = ParseActionBinding(pv->AsString());
            if (auto* pv = val.Find("hide_ui"); pv && pv->IsString()) p.hide_ui = ParseActionBinding(pv->AsString());
            if (auto* pv = val.Find("skip_key"); pv && pv->IsString()) p.skip_key = ParseActionBinding(pv->AsString());
            if (auto* pv = val.Find("clean_shot"); pv && pv->IsBool()) p.clean_shot = pv->AsBool();
            if (auto* pv = val.Find("hide_delay_ms"); pv && pv->IsNumber()) p.hide_delay_ms = ClampInt(pv->AsInt(), 80, 2000);
            if (auto* pv = val.Find("quick_save"); pv && pv->IsString()) p.quick_save = ParseActionBinding(pv->AsString());
            if (auto* pv = val.Find("quick_load"); pv && pv->IsString()) p.quick_load = ParseActionBinding(pv->AsString());
            if (auto* pv = val.Find("replay"); pv && pv->IsString()) p.replay = ParseActionBinding(pv->AsString());
            if (auto* pv = val.Find("auto_mode"); pv && pv->IsString()) p.auto_mode = ParseActionBinding(pv->AsString());
            cfg.presets[name] = p;
        }
    }
    EnsureDefaultPresets(cfg);

    if (auto* v = root.Find("game_overrides"); v && v->IsObject()) {
        for (const auto& [target, val] : v->AsObject()) {
            if (!val.IsObject()) continue;
            GameOverride ov;
            ov.target = target;
            if (auto* ovv = val.Find("preset"); ovv && ovv->IsString()) ov.preset = ovv->AsString();
            if (auto* ovv = val.Find("mouse_sensitivity"); ovv && ovv->IsNumber()) {
                ov.mouse_sensitivity = ClampDouble(ovv->AsNumber(), 1.0, 60.0);
            }
            if (auto* ovv = val.Find("turbo_interval_ms"); ovv && ovv->IsNumber()) {
                ov.turbo_interval_ms = ClampInt(ovv->AsInt(), 30, 1000);
            }
            cfg.game_overrides[NormalizePathLower(target)] = std::move(ov);
        }
    }

    if (cfg.presets.find(cfg.default_preset) == cfg.presets.end()) {
        cfg.default_preset = "mouse_default";
    }

    out = std::move(cfg);
    return true;
}

bool LoadConfigFile(const std::wstring& path, AppConfig& out, std::string& error) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) {
        error = "Could not open config file";
        return false;
    }
    std::string data;
    char buf[4096];
    size_t n = 0;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        data.append(buf, n);
    }
    std::fclose(f);
    return DeserializeConfig(data, out, error);
}

bool SaveConfigFileAtomic(const std::wstring& path, const AppConfig& config, std::string& error) {
    std::string content = SerializeConfig(config);
    std::wstring tmp = path + L".tmp";
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") != 0 || !f) {
        error = "Failed to open temporary config file for write";
        return false;
    }
    size_t written = std::fwrite(content.data(), 1, content.size(), f);
    std::fclose(f);
    if (written != content.size()) {
        DeleteFileW(tmp.c_str());
        error = "Failed to write full config content";
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        error = "Failed to replace config file";
        return false;
    }
    return true;
}

} // namespace galpad
