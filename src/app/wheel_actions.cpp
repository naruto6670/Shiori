#include "app/app_controller.h"
#include "config/presets.h"
#include "core/matcher.h"
#include "output/game_audio.h"
#include <algorithm>
#include <cmath>

namespace galpad {
namespace {
const char* PointName(Slot slot) {
    switch (slot) {
    case Slot::Save: return "save";
    case Slot::Load: return "load";
    case Slot::Auto: return "auto";
    case Slot::Replay: return "replay";
    default: return "";
    }
}
bool InsideTarget(HWND target, POINT screen) {
    HWND hit = WindowFromPoint(screen);
    return hit && GetAncestor(hit, GA_ROOT) == target && GetForegroundWindow() == target;
}
}
void AppController::Tap(const ActionBinding& key) {
    if (key.kind == BindingKind::None) return;
    OutputCommand cmd;
    cmd.type = key.kind == BindingKind::Key ? OutputCommandType::KeyTap : OutputCommandType::MouseClick;
    cmd.vk = key.vk;
    cmd.mouse_button = key.kind;
    emitter_.Execute(cmd);
}

void AppController::ChoosePreset(const WheelFrame& frame, HWND target, bool preview,
                                 const std::string& exe, uint64_t now) {
    if (!preview && exe.empty()) {
        mapper_.CancelWheel();
        wheel_window_.Hide();
        ShowOsdIfEnabled("无法识别当前游戏");
        return;
    }
    if (!card_active_) {
        choice_ids_ = PresetIds(config_);
        choice_ids_.push_back(""); // Remove only the explicit in-game selection.
        auto it = std::find(choice_ids_.begin(),choice_ids_.end(),
                            preview ? config_.default_preset : current_match_.preset_name);
        choice_index_ = it == choice_ids_.end() ? 0 : int(it-choice_ids_.begin());
        card_active_ = true;
    }
    const int count = static_cast<int>(choice_ids_.size());
    if (frame.visible) {
        wheel_target_ = target;
        if (frame.step) {
            choice_index_ = (choice_index_ + frame.step + count) % count;
            auto id = choice_ids_[choice_index_];
            bool follow = id.empty();
            if (follow) {
                auto base = config_;
                base.game_presets.erase(exe);
                id = preview ? base.default_preset : MatchTargetWindow(base,run_mode_,exe).preset_name;
            }
            auto d = Describe(id,config_.presets.at(id));
            card_.index = choice_index_;
            card_.scope = Utf8ToWide(preview ? "预设预览" : watcher_.CurrentWindow().exe_name_utf8)
                + L"     ·     " + std::to_wstring(choice_index_+1) + L" / " + std::to_wstring(count);
            card_.title = Utf8ToWide(follow ? "跟随默认" : d.title);
            card_.hint = Utf8ToWide(follow ? "取消这款游戏的单独选择，恢复「"+d.title+"」。" : d.hint);
            const auto& p = config_.presets.at(id);
            auto label = [](const ActionBinding& b) { return Utf8ToWide(KeyLabel(b)); };
            card_.keys = {label(p.advance),label(p.hide_ui),label(p.back),
                          label(p.menu),label(p.skip_key),label(p.auto_mode)};
            card_.direction = frame.step;
            card_.footer = preview ? L"十字键 ← → 浏览     ·     松开 LB 退出预览" :
                L"← → 切换      ·      松开 LB 应用      ·      B 取消";
            osd_.Hide();
        }
        wheel_window_.Draw(target,frame,false,now,&card_);
        return;
    }
    card_active_ = false;
    wheel_target_ = nullptr;
    if (preview || frame.op != WheelOp::ChoosePreset) return;
    const auto& id = choice_ids_[choice_index_];
    auto next = config_;
    if (id.empty()) next.game_presets.erase(exe);
    else next.game_presets[exe] = id;
    std::string error;
    if (!SaveConfigFileAtomic(GetConfigPath(),next,error)) {
        ShowOsdIfEnabled("预设保存失败，已保留原设置");
        return;
    }
    config_.game_presets = std::move(next.game_presets);
    ApplyMatchState(true);
    ShowOsdIfEnabled((id.empty()?"已恢复默认 · ":"已为此游戏保存 · ") + CurrentPresetTitle(),1700);
}

void AppController::HandleWheel(const WheelFrame& frame, const ProfilePreset& preset, uint64_t now) {
    if (!frame.choosing) card_active_ = false;
    if (!frame.visible) wheel_window_.Hide();
    if (!frame.visible && frame.op == WheelOp::None) { wheel_target_ = nullptr; return; }
    const auto& info = watcher_.CurrentWindow();
    HWND target = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(target, &pid);
    const bool preview = pid == GetCurrentProcessId();
    if (!preview && (target != info.hwnd || pid != info.pid)) target = nullptr;
    if (!target || target != GetForegroundWindow() || (wheel_target_ && wheel_target_ != target)) {
        wheel_window_.Hide();
        wheel_target_ = nullptr;
        mapper_.CancelWheel();
        card_active_ = false;
        return;
    }
    const auto exe = NormalizePathLower(info.exe_path_utf8);
    if (frame.choosing) {
        ChoosePreset(frame,target,preview,exe,now);
        return;
    }
    const auto name = PointName(frame.slot);
    auto game = config_.wheel_points.find(exe);
    const auto key = frame.slot == Slot::Save ? preset.quick_save :
                     frame.slot == Slot::Load ? preset.quick_load :
                     frame.slot == Slot::Auto ? preset.auto_mode : preset.replay;
    bool learned = !preview && game != config_.wheel_points.end() && game->second.contains(name);
    if (frame.visible) {
        wheel_target_ = target;
        osd_.Hide();
        auto view = frame;
        view.bound = key.kind != BindingKind::None;
        wheel_window_.Draw(target, view, learned, now);
        return;
    }
    wheel_target_ = nullptr;
    if (preview || !info.pid || exe.empty()) {
        ShowOsdIfEnabled("请切换到游戏窗口");
        return;
    }

    RECT rc{};
    if (!GetClientRect(target,&rc) || rc.right < 2 || rc.bottom < 2) return;
    if (frame.op == WheelOp::Learn || frame.op == WheelOp::Forget) {
        if (!CanLearn(frame.slot)) return;
        auto next = config_;
        if (frame.op == WheelOp::Learn) {
            POINT pt{};
            if (!GetCursorPos(&pt) || !InsideTarget(target,pt) ||
                !ScreenToClient(target,&pt) || !PtInRect(&rc,pt)) {
                ShowOsdIfEnabled("请先把光标放在游戏按钮上");
                return;
            }
            next.wheel_points[exe][name] = {double(pt.x)/(rc.right-1),double(pt.y)/(rc.bottom-1)};
        } else {
            next.wheel_points[exe].erase(name);
            if (next.wheel_points[exe].empty()) next.wheel_points.erase(exe);
        }
        std::string err;
        if (!SaveConfigFileAtomic(GetConfigPath(),next,err)) {
            ShowOsdIfEnabled("记忆写入失败");
            return;
        }
        config_.wheel_points = std::move(next.wheel_points);
        ShowOsdIfEnabled(frame.op == WheelOp::Learn ? "已记忆当前游戏的按钮位置" : "已清除按钮位置");
        return;
    }

    switch(frame.slot) {
    case Slot::Mute:
    case Slot::Louder:
    case Slot::Quieter:
        ShowOsdIfEnabled(ChangeGameAudio(info.pid,frame.slot == Slot::Mute ? 0 : frame.slot == Slot::Louder ? 10 : -10));
        return;
    case Slot::Snip:
        emitter_.Execute({OutputCommandType::ScreenshotSnip});
        return;
    default: break;
    }
    if (!CanLearn(frame.slot)) return;
    if (learned) {
        const auto& pt = game->second.at(name);
        POINT cursor{}, at{std::lround(pt.x*(rc.right-1)), std::lround(pt.y*(rc.bottom-1))};
        if (!GetCursorPos(&cursor) || !ClientToScreen(target,&at) || !InsideTarget(target,at) ||
            !SetCursorPos(at.x,at.y)) {
            ShowOsdIfEnabled("按钮位置被遮挡，已取消");
            return;
        }
        POINT actual{};
        if (!GetCursorPos(&actual) || actual.x != at.x || actual.y != at.y || !InsideTarget(target,actual)) {
            SetCursorPos(cursor.x,cursor.y);
            return;
        }
        Tap({BindingKind::MouseLeft,0});
        restore_cursor_ = cursor;
        click_at_ = at;
        restore_due_ = GetTickCount64()+75;
    } else {
        if (key.kind == BindingKind::None) {
            ShowOsdIfEnabled("请在设置中填写该预设的游戏快捷键", 2500);
            return;
        }
        Tap(key);
    }
    if (config_.rumble_enabled)
        input_.TriggerRumble(frame.slot==Slot::Save ? RumbleEvent::QuickSave :
                             frame.slot==Slot::Load ? RumbleEvent::QuickLoad : RumbleEvent::Click,now);
}

void AppController::BeginCleanShot(const ProfilePreset& preset) {
    const auto& info = watcher_.CurrentWindow();
    if (!info.hwnd || info.hwnd != GetForegroundWindow() || !info.pid ||
        info.pid == GetCurrentProcessId() || preset.hide_ui.kind == BindingKind::None || mapper_.IsSkipHeld()) {
        ShowOsdIfEnabled("请在游戏中停止快进并确认隐藏键");
        return;
    }
    osd_.Hide();
    shot_target_ = info.hwnd;
    restore_key_ = preset.hide_ui;
    Tap(restore_key_);
    shot_due_ = GetTickCount64() + preset.hide_delay_ms;
}

void AppController::FinishCleanShot(bool capture) {
    HWND target = shot_target_;
    if (!target) return;
    shot_target_ = nullptr;
    if (!IsWindow(target) || target != GetForegroundWindow()) {
        ShowOsdIfEnabled("已取消截图，返回游戏后可按 Y 恢复对话框");
        return;
    }
    if (capture) {
        auto mode = config_.screenshot_mode == ScreenshotMode::ActiveWindow ?
            CaptureTarget::ActiveWindow : CaptureTarget::ActiveMonitor;
        ExecuteCapture(mode,config_.screenshot_dir,target);
        if (config_.rumble_enabled) input_.TriggerRumble(RumbleEvent::Screenshot,GetTickCount64());
    }
    if (GetForegroundWindow() == target) Tap(restore_key_);
}
}
