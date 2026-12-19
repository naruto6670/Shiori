#pragma once

#include "core/mapper_engine.h"
#include "core/types.h"
#include "input/xinput_provider.h"
#include "output/screenshot.h"
#include "output/win32_emitter.h"
#include "system/window_watcher.h"
#include "ui/osd_window.h"
#include "ui/wheel_window.h"
#include "ui/settings_window.h"
#include "ui/tray_icon.h"

#include <windows.h>
#include <string>

namespace galpad {

class AppController {
public:
    AppController() = default;
    ~AppController();

    bool Initialize(HINSTANCE hinst);
    void Shutdown();
    int RunMessageLoop();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void OnTimer();
    void OnTrayMessage(LPARAM lp);
    void OnCommand(WORD id);
    void OnForegroundChanged(const WindowInfo& info);

    void LoadOrCreateConfig();
    bool SaveConfig(const AppConfig& cfg, bool show_toast);
    void ApplyMatchState(bool force_ui_refresh = false);
    void ReleaseAllInputs();
    void CycleRunMode();
    void SetRunMode(RunMode mode);
    void AddLastWindowToWhitelist(bool add_dir);
    void ExecuteCapture(CaptureTarget target, const std::string& dir_utf8, HWND target_hwnd);
    void ShowMainGui();
    GuiLiveStatus BuildLiveStatus() const;
    void UpdateTrayAndTimer();
    void ShowOsdIfEnabled(const std::string& utf8_text, UINT duration_ms = 1100);
    std::wstring GetConfigDir() const;
    std::wstring GetConfigPath() const;
    const ProfilePreset& ResolvePreset(const std::string& name) const;

    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT current_timer_ms_ = 0;

    AppConfig config_;
    RunMode run_mode_ = RunMode::ForceOn;
    MatchResult current_match_{};
    bool is_elevated_ = false;
    bool elevated_warned_for_pid_ = false;
    DWORD last_warned_pid_ = 0;

    XInputProvider input_;
    Win32Emitter emitter_;
    WindowWatcher watcher_;
    MapperEngine mapper_;
    WheelWindow wheel_window_;
    PresetCard card_;
    bool card_active_ = false;
    int choice_index_ = 0;
    std::vector<std::string> choice_ids_;
    std::string CurrentPresetTitle() const;
    void ChoosePreset(const WheelFrame& frame, HWND target, bool preview,
                      const std::string& exe, uint64_t now);
    POINT restore_cursor_{}, click_at_{};
    uint64_t restore_due_ = 0;
    HWND wheel_target_ = nullptr;
    HWND shot_target_ = nullptr;
    uint64_t shot_due_ = 0;
    ActionBinding restore_key_{};
    void HandleWheel(const WheelFrame& frame, const ProfilePreset& preset, uint64_t now);
    void FinishCleanShot(bool capture);
    void BeginCleanShot(const ProfilePreset& preset);
    void Tap(const ActionBinding& key);
    TrayIcon tray_;
    OsdWindow osd_;
    SettingsWindow settings_;
};

} // namespace galpad
