#include "brand/brand.h"
#include "app/app_controller.h"
#include "config/presets.h"
#include "core/matcher.h"

#include <shellapi.h>
#include <algorithm>

namespace galpad {
namespace {
constexpr wchar_t kAppClassName[] = L"GalPadHiddenHostClass";
constexpr UINT_PTR kTimerPoll = 1;
constexpr UINT kPollActiveMs = 8;
constexpr UINT kPollIdleConnectedMs = 80;
constexpr UINT kPollDisconnectedMs = 300;
} // namespace

AppController::~AppController() {
    Shutdown();
}

std::wstring AppController::GetConfigDir() const {
    wchar_t exe_path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return L".";
    std::wstring path(exe_path, len);
    size_t pos = path.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : path.substr(0, pos);
}

std::wstring AppController::GetConfigPath() const {
    return GetConfigDir() + L"\\config.json";
}

const ProfilePreset& AppController::ResolvePreset(const std::string& name) const {
    auto it = config_.presets.find(name);
    if (it != config_.presets.end()) return it->second;
    it = config_.presets.find(config_.default_preset);
    if (it != config_.presets.end()) return it->second;
    it = config_.presets.find("mouse_default");
    return it->second;
}

void AppController::LoadOrCreateConfig() {
    std::wstring path = GetConfigPath();
    std::string err;
    if (LoadConfigFile(path, config_, err)) {
        run_mode_ = config_.default_run_mode;
        return;
    }
    config_ = MakeDefaultConfig();
    run_mode_ = config_.default_run_mode;
    SaveConfigFileAtomic(path, config_, err);
}

bool AppController::SaveConfig(const AppConfig& cfg, bool show_toast) {
    auto updated = cfg;
    updated.wheel_points = config_.wheel_points;
    updated.game_presets = config_.game_presets;
    std::string err;
    if (!SaveConfigFileAtomic(GetConfigPath(),updated,err)) {
        MessageBoxW(nullptr,L"无法写入 config.json，请检查配置目录。",brand::name,MB_ICONERROR);
        return false;
    }
    config_ = std::move(updated);
    ReleaseAllInputs();
    ApplyMatchState(true);
    if (show_toast) {
        ShowOsdIfEnabled("\xE9\x85\x8D\xE7\xBD\xAE\xE5\xB7\xB2\xE4\xBF\x9D\xE5\xAD\x98"); // 配置已保存
    }
    return true;
}

void AppController::ReleaseAllInputs() {
    wheel_window_.Hide();
    card_active_ = false;
    wheel_target_ = nullptr;
    FinishCleanShot(false);
    std::vector<OutputCommand> rel_cmds;
    mapper_.ReleaseAll(rel_cmds);
    emitter_.ExecuteBatch(rel_cmds);
    emitter_.ReleaseAll();
    input_.StopRumble();
}

void AppController::ShowOsdIfEnabled(const std::string& utf8_text, UINT duration_ms) {
    if (!config_.osd_enabled || utf8_text.empty()) return;
    osd_.ShowToast(Utf8ToWide(utf8_text), duration_ms);
}

bool AppController::Initialize(HINSTANCE hinst) {
    hinst_ = hinst;
    is_elevated_ = WindowWatcher::IsSelfElevated();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &AppController::WndProc;
    wc.hInstance = hinst;
    wc.lpszClassName = kAppClassName;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(
        0, kAppClassName, brand::name, 0,
        0, 0, 0, 0,
        HWND_MESSAGE, nullptr, hinst, this
    );
    if (!hwnd_) return false;

    LoadOrCreateConfig();
    input_.Initialize();
    osd_.Create(hinst);
    tray_.Create(hwnd_);

    watcher_.Start([this](const WindowInfo& info) {
        OnForegroundChanged(info);
    });

    ApplyMatchState(true);
    ShowMainGui();
    ShowOsdIfEnabled("栞 Shiori 已启动");
    return true;
}

void AppController::Shutdown() {
    if (hwnd_) {
        KillTimer(hwnd_, kTimerPoll);
    }
    watcher_.Stop();
    settings_.Close();
    ReleaseAllInputs();
    tray_.Destroy();
    osd_.Destroy();
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

int AppController::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (settings_.HandleKey(msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void AppController::OnForegroundChanged(const WindowInfo& info) {
    if (info.hwnd != wheel_target_) {
        wheel_window_.Hide();
        card_active_ = false;
        mapper_.CancelWheel();
        wheel_target_ = nullptr;
    }
    if (shot_target_ && info.hwnd != shot_target_) FinishCleanShot(false);
    mapper_.CancelQuickAction();
    MatchResult next = MatchTargetWindow(config_, run_mode_, info.exe_path_utf8);
    bool was_active = current_match_.active;
    current_match_ = next;

    if (was_active && !current_match_.active) {
        ReleaseAllInputs();
    }

    if (current_match_.active && info.elevated && !is_elevated_ && info.pid != last_warned_pid_) {
        last_warned_pid_ = info.pid;
        elevated_warned_for_pid_ = true;
        ShowOsdIfEnabled("\xE7\x9B\xAE\xE6\xA0\x87\xE4\xB8\xBA\xE7\xAE\xA1\xE7\x90\x86\xE5\x91\x98\xE7\xAA\x97\xE5\x8F\xA3\xEF\xBC\x8C\xE8\xAF\xB7\xE5\x9C\xA8\xE6\x89\x98\xE7\x9B\x98\xE6\x8F\x90\xE6\x9D\x83\xE9\x87\x8D\xE5\x90\xAF", 2400);
    } else if (!info.elevated) {
        elevated_warned_for_pid_ = false;
    }

    UpdateTrayAndTimer();
}

void AppController::ApplyMatchState(bool force_ui_refresh) {
    const WindowInfo& info = watcher_.CurrentWindow();
    MatchResult next = MatchTargetWindow(config_, run_mode_, info.exe_path_utf8);
    bool changed = (next.active != current_match_.active || next.preset_name != current_match_.preset_name);
    current_match_ = next;
    if (!current_match_.active && changed) {
        ReleaseAllInputs();
    }
    if (changed || force_ui_refresh) {
        UpdateTrayAndTimer();
    }
}

std::string AppController::CurrentPresetTitle() const {
    return Describe(current_match_.preset_name,ResolvePreset(current_match_.preset_name)).title;
}

GuiLiveStatus AppController::BuildLiveStatus() const {
    GuiLiveStatus s;
    s.device_utf8 = input_.DeviceSummaryUtf8();
    s.run_mode = run_mode_;
    s.is_elevated = is_elevated_;
    if (run_mode_ == RunMode::ForceOff) {
        s.state_utf8 = "已暂停";
    } else if (current_match_.active) {
        s.state_utf8 = mapper_.IsSkipHeld()
            ? ("快进中 (" + CurrentPresetTitle() + ")")
            : ("生效中 (" + CurrentPresetTitle() + ")");
    } else {
        s.state_utf8 = "避让待机";
    }
    const WindowInfo& last = watcher_.LastExternalWindow();
    s.window_utf8 = last.exe_path_utf8.empty() ? "" : (last.exe_name_utf8 + "  (" + last.title_utf8 + ")");
    return s;
}

void AppController::ShowMainGui() {
    GuiCallbacks cbs;
    cbs.on_save = [this](const AppConfig& updated) { return SaveConfig(updated, true); };
    cbs.on_test_rumble = [this]() {
        if (input_.IsConnected()) input_.TriggerRumble(RumbleEvent::Click, GetTickCount64());
        else ShowOsdIfEnabled("未连接手柄");
    };
    cbs.on_open_config = [this]() {
        ShellExecuteW(nullptr, L"open", GetConfigPath().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    cbs.on_set_run_mode = [this](RunMode m) { SetRunMode(m); };
    cbs.on_test_screenshot = [this](const std::string& dir, ScreenshotMode mode) {
        HWND target = watcher_.LastExternalWindow().hwnd;
        if (!target || !IsWindow(target)) target = GetForegroundWindow();
        if (mode == ScreenshotMode::ActiveWindow) {
            ExecuteCapture(CaptureTarget::ActiveWindow, dir, target);
        } else if (mode == ScreenshotMode::SnippingTool) {
            OutputCommand cmd;
            cmd.type = OutputCommandType::ScreenshotSnip;
            emitter_.Execute(cmd);
        } else if (mode == ScreenshotMode::SilentFullscreen) {
            OutputCommand cmd;
            cmd.type = OutputCommandType::ScreenshotSilent;
            emitter_.Execute(cmd);
        } else {
            ExecuteCapture(CaptureTarget::ActiveMonitor, dir, target);
        }
    };
    cbs.on_open_screenshot_dir = [this](const std::string& dir) {
        std::wstring wd = Utf8ToWide(dir.empty() ? config_.screenshot_dir : dir);
        ShellExecuteW(nullptr, L"open", wd.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    cbs.on_exit_app = [this]() { PostQuitMessage(0); };

    settings_.Show(hinst_, config_, BuildLiveStatus(),
                   watcher_.LastExternalWindow().exe_path_utf8, std::move(cbs));
}

void AppController::ExecuteCapture(CaptureTarget target, const std::string& dir_utf8, HWND target_hwnd) {
    CaptureResult cr = CaptureAndSavePng(target_hwnd, target, dir_utf8);
    if (cr.ok) {
        ShowOsdIfEnabled("已截图: " + WideToUtf8(cr.file_name), 1500);
    } else {
        ShowOsdIfEnabled("截图失败: " + cr.error_utf8, 2200);
    }
}

void AppController::UpdateTrayAndTimer() {
    TrayStateColor color = TrayStateColor::IdleGray;
    std::string state_utf8;
    if (run_mode_ == RunMode::ForceOff) {
        color = TrayStateColor::Paused;
        state_utf8 = "已暂停";
    } else if (current_match_.active) {
        if (mapper_.IsSkipHeld()) {
            color = TrayStateColor::SkipOrange;
            state_utf8 = "快进中";
        } else {
            color = TrayStateColor::ActiveRose;
            state_utf8 = "生效中";
        }
    } else {
        color = TrayStateColor::IdleGray;
        state_utf8 = "避让待机";
    }

    std::string tip = "栞 Shiori  ·  " + state_utf8;
    if (!input_.IsConnected()) {
        tip += " | 未连接";
    } else if (current_match_.active) {
        tip += " | " + CurrentPresetTitle();
    }
    tray_.UpdateStatus(color, Utf8ToWide(tip));

    if (settings_.IsOpen()) {
        settings_.UpdateLiveStatus(BuildLiveStatus(), watcher_.LastExternalWindow().exe_path_utf8);
    }

    UINT desired = kPollDisconnectedMs;
    if (input_.IsConnected()) {
        desired = current_match_.active ? kPollActiveMs : kPollIdleConnectedMs;
    }
    if (desired != current_timer_ms_ && hwnd_) {
        current_timer_ms_ = desired;
        SetTimer(hwnd_, kTimerPoll, desired, nullptr);
    }
}

void AppController::OnTimer() {
    uint64_t now_ms = GetTickCount64();
    if (restore_due_ && now_ms >= restore_due_) {
        POINT cursor{};
        if (GetCursorPos(&cursor) && cursor.x == click_at_.x && cursor.y == click_at_.y)
            SetCursorPos(restore_cursor_.x, restore_cursor_.y);
        restore_due_ = 0;
    }
    bool prev_conn = input_.IsConnected();
    PadState pad = input_.Poll(now_ms);
    if (prev_conn != pad.connected) {
        if (!pad.connected) ReleaseAllInputs();
        UpdateTrayAndTimer();
    }

    const ProfilePreset& preset = ResolvePreset(current_match_.preset_name);
    if (shot_target_) {
        if (GetForegroundWindow() != shot_target_ || !pad.connected) FinishCleanShot(false);
        else if (now_ms >= shot_due_) FinishCleanShot(true);
        return;
    }
    bool prev_skip = mapper_.IsSkipHeld();
    MapperOutput out = mapper_.Update(
        pad,
        config_,
        preset,
        current_match_.mouse_sensitivity,
        current_match_.turbo_interval_ms,
        current_match_.active,
        now_ms
    );

    if (!out.commands.empty()) {
        for (const auto& cmd : out.commands) {
            if (cmd.type == OutputCommandType::ScreenshotMonitor) {
                ExecuteCapture(CaptureTarget::ActiveMonitor, config_.screenshot_dir, watcher_.CurrentWindow().hwnd);
            } else if (cmd.type == OutputCommandType::ScreenshotWindow) {
                ExecuteCapture(CaptureTarget::ActiveWindow, config_.screenshot_dir, watcher_.CurrentWindow().hwnd);
            } else {
                emitter_.Execute(cmd);
            }
        }
    }

    HandleWheel(out.wheel, preset, now_ms);
    if (out.event.clean_shot) BeginCleanShot(preset);

    // Pause releases inputs and stops both motors before the confirmation pulse.
    if (out.event.run_mode_cycle_requested) CycleRunMode();
    if (config_.rumble_enabled && out.event.rumble != RumbleEvent::None) {
        input_.TriggerRumble(out.event.rumble, GetTickCount64());
    }

    if (!out.event.run_mode_cycle_requested) {
        if (!out.event.osd_text_utf8.empty()) {
            ShowOsdIfEnabled(out.event.osd_text_utf8);
        }
        if (prev_skip != mapper_.IsSkipHeld()) {
            UpdateTrayAndTimer();
        }
    }
}

void AppController::CycleRunMode() {
    if (run_mode_ == RunMode::ForceOn) SetRunMode(RunMode::ForceOff);
    else if (run_mode_ == RunMode::ForceOff) SetRunMode(RunMode::ForceOn);
    else SetRunMode(RunMode::ForceOff);
}

void AppController::SetRunMode(RunMode mode) {
    run_mode_ = mode;
    if (mode == RunMode::ForceOff) {
        ReleaseAllInputs();
    }
    ApplyMatchState(true);
    ShowOsdIfEnabled(RunModeDisplayUtf8(mode));
}

void AppController::AddLastWindowToWhitelist(bool add_dir) {
    const WindowInfo& last = watcher_.LastExternalWindow();
    if (last.exe_path_utf8.empty()) return;

    if (add_dir) {
        size_t pos = last.exe_path_utf8.find_last_of("\\/");
        if (pos == std::string::npos) return;
        std::string dir = last.exe_path_utf8.substr(0, pos);
        std::string norm = NormalizePathLower(dir);
        bool exists = false;
        for (const auto& d : config_.whitelist_dirs) {
            if (NormalizePathLower(d) == norm) {
                exists = true;
                break;
            }
        }
        if (!exists) config_.whitelist_dirs.push_back(dir);
        SaveConfig(config_, false);
        ShowOsdIfEnabled("已加入目录白名单");
    } else {
        std::string norm = NormalizePathLower(last.exe_path_utf8);
        bool exists = false;
        for (const auto& e : config_.whitelist_exes) {
            if (NormalizePathLower(e) == norm) {
                exists = true;
                break;
            }
        }
        if (!exists) config_.whitelist_exes.push_back(last.exe_path_utf8);
        SaveConfig(config_, false);
        ShowOsdIfEnabled("\xE5\xB7\xB2\xE5\x8A\xA0\xE5\x85\xA5\xE7\x99\xBD\xE5\x90\x8D\xE5\x8D\x95: " + last.exe_name_utf8);
    }

    if (config_.rumble_enabled) {
        input_.TriggerRumble(RumbleEvent::WhitelistAdded, GetTickCount64());
    }
}

void AppController::OnTrayMessage(LPARAM lp) {
    if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
        const WindowInfo& last = watcher_.LastExternalWindow();
        std::string state = current_match_.active
            ? ("\xE7\x94\x9F\xE6\x95\x88 (" + CurrentPresetTitle() + ")")
            : "\xE9\x81\xBF\xE8\xAE\xA9\xE5\xBE\x85\xE6\x9C\xBA";
        std::string line = input_.DeviceSummaryUtf8() + " | " + state;
        bool warn_elev = current_match_.active && watcher_.CurrentWindow().elevated && !is_elevated_;
        tray_.ShowContextMenu(
            hwnd_,
            run_mode_,
            Utf8ToWide(line),
            Utf8ToWide(last.exe_name_utf8),
            is_elevated_,
            warn_elev
        );
    } else if (lp == WM_LBUTTONDBLCLK) {
        OnCommand(IDM_OPEN_SETTINGS);
    }
}

void AppController::OnCommand(WORD id) {
    switch (id) {
    case IDM_MODE_AUTO: SetRunMode(RunMode::Auto); break;
    case IDM_MODE_FORCE_ON: SetRunMode(RunMode::ForceOn); break;
    case IDM_MODE_FORCE_OFF: SetRunMode(RunMode::ForceOff); break;
    case IDM_ADD_LAST_WINDOW: AddLastWindowToWhitelist(false); break;
    case IDM_ADD_LAST_DIR: AddLastWindowToWhitelist(true); break;
    case IDM_OPEN_SETTINGS:
        ShowMainGui();
        break;
    case IDM_RELOAD_CONFIG:
        ReleaseAllInputs();
        LoadOrCreateConfig();
        ApplyMatchState(true);
        ShowOsdIfEnabled("\xE9\x85\x8D\xE7\xBD\xAE\xE5\xB7\xB2\xE9\x87\x8D\xE8\xBD\xBD"); // 配置已重载
        break;
    case IDM_OPEN_CONFIG_DIR:
        ShellExecuteW(nullptr, L"open", GetConfigDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    case IDM_RESTART_ADMIN:
        if (WindowWatcher::RestartAsAdmin(nullptr)) {
            PostQuitMessage(0);
        }
        break;
    case IDM_EXIT:
        PostQuitMessage(0);
        break;
    }
}

LRESULT CALLBACK AppController::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppController* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<AppController*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppController*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
    case WM_TIMER:
        if (wp == kTimerPoll) {
            self->OnTimer();
            return 0;
        }
        break;
    case WM_GALPAD_TRAY:
        self->OnTrayMessage(lp);
        return 0;
    case WM_COMMAND:
        self->OnCommand(LOWORD(wp));
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMSUSPEND) {
            self->ReleaseAllInputs();
        }
        break;
    case WM_QUERYENDSESSION:
    case WM_ENDSESSION:
        self->ReleaseAllInputs();
        break;
    case WM_DESTROY:
        self->ReleaseAllInputs();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace galpad
