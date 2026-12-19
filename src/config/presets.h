#pragma once
#include "config/config_store.h"
#include <algorithm>

namespace galpad {
struct PresetInfo {
    std::string title, hint, primary, secondary;
};

inline std::string KeyLabel(const ActionBinding& b) {
    if (b.kind == BindingKind::MouseLeft) return "左键";
    if (b.kind == BindingKind::MouseRight) return "右键";
    if (b.kind == BindingKind::MouseMiddle) return "中键";
    if (b.kind == BindingKind::None) return "未设";
    auto s = ActionBindingToString(b);
    if (s == "space") return "空格";
    if (s == "enter") return "回车";
    if (s == "esc") return "Esc";
    if (s == "ctrl") return "Ctrl";
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] -= 'a'-'A';
    return s;
}

inline PresetInfo Describe(const std::string& id, const ProfilePreset& p) {
    PresetInfo d;
    if (id=="keyboard_nav") {
        d.title="回车推进"; d.hint="新游戏先试这套。光标停在选项上也能用回车确认。";
    } else if (id=="mouse_space") {
        d.title="左键推进"; d.hint="回车没反应时试这套。把光标放在对话区再按 A。";
    } else if (id=="renpy") {
        d.title="空格推进 · Ren’Py"; d.hint="空格会推进剧情、H 能隐藏对话框时选这套。";
    } else if (id=="middle_hide") {
        d.title="中键隐藏"; d.hint="空格会推进、中键能隐藏时用。B 发右键，Start 发 Esc。";
    } else if (id=="mouse_default") {
        d.title="右键隐藏"; d.hint="右键能隐藏对话框、中键能开启自动播放时选这套。";
    } else {
        d.title=id=="keyboard_enter" ? "回车推进 · 旧版" : id;
        d.hint="自定义预设，请对照下方按键确认。";
    }
    d.primary="A 推进  "+KeyLabel(p.advance)+"     Y 隐藏  "+KeyLabel(p.hide_ui)+"     B 返回  "+KeyLabel(p.back);
    d.secondary="Start 菜单  "+KeyLabel(p.menu)+"     X 快进  "+KeyLabel(p.skip_key)+"     R3 自动  "+KeyLabel(p.auto_mode);
    return d;
}

inline std::vector<std::string> PresetIds(const AppConfig& cfg) {
    std::vector<std::string> ids;
    for (auto id : {"keyboard_nav","mouse_space","renpy","middle_hide","mouse_default"})
        if (cfg.presets.contains(id)) ids.emplace_back(id);
    for (const auto& [id,p] : cfg.presets) {
        if (std::find(ids.begin(),ids.end(),id)!=ids.end()) continue;
        if (id=="keyboard_enter" && cfg.default_preset!=id && cfg.presets.contains("keyboard_nav")) {
            auto alias = p;
            alias.name = cfg.presets.at("keyboard_nav").name;
            if (alias == cfg.presets.at("keyboard_nav")) continue;
        }
        ids.push_back(id);
    }
    return ids;
}
}
