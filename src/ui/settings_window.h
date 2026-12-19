#pragma once

#include "core/types.h"
#include <windows.h>
#include <functional>
#include <string>

namespace galpad {

struct GuiLiveStatus {
    std::string device_utf8;
    std::string state_utf8;
    std::string window_utf8;
    RunMode run_mode = RunMode::ForceOn;
    bool is_elevated = false;
};

struct GuiCallbacks {
    std::function<bool(const AppConfig&)> on_save;
    std::function<void()> on_open_config;
    std::function<void()> on_test_rumble;
    std::function<void(RunMode)> on_set_run_mode;
    std::function<void(const std::string& dir_utf8, ScreenshotMode mode)> on_test_screenshot;
    std::function<void(const std::string& dir_utf8)> on_open_screenshot_dir;
    std::function<void()> on_exit_app;
};

class SettingsWindow {
public:
    SettingsWindow() = default;
    ~SettingsWindow();

    void Show(HINSTANCE hinst,
              const AppConfig& config,
              const GuiLiveStatus& live,
              const std::string& last_exe_path_utf8,
              GuiCallbacks callbacks);
    void UpdateLiveStatus(const GuiLiveStatus& live, const std::string& last_exe_path_utf8);
    bool HandleKey(MSG& msg);
    void Hide();
    void Close();
    bool IsOpen() const { return hwnd_ != nullptr && IsWindowVisible(hwnd_); }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    enum class Page { Overview, Presets, Feel, Capture, Games, All };
    struct Control {
        HWND handle;
        Page page;
        int x,y,w,h;
        bool edit;
    };
    std::vector<Control> controls_;
    Page page_ = Page::Overview;
    ULONG_PTR gdip_ = 0;
    float scale_ = 1;
    int hover_ = -1;
    bool populating_ = false;
    bool changed_ = false;
    bool saved_ = false;
    static LRESULT CALLBACK ChildProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    void Layout(UINT dpi, RECT work);
    void SetPage(Page page);
    void Paint(HDC dc);
    void PaintButton(const DRAWITEMSTRUCT& item);
    void BuildControls();
    void PopulateFromConfig(const AppConfig& config);
    void RefreshStatusLabels();
    bool ReadToConfig(AppConfig& out);
    void BrowseScreenshotDir();
    void OnCommand(WORD id, WORD code);

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;

    AppConfig editing_config_;
    GuiLiveStatus live_;
    std::string last_exe_path_;
    GuiCallbacks cb_;

    HWND edit_shot_dir_ = nullptr;
    HWND combo_shot_ = nullptr;
    HWND edit_dirs_ = nullptr;
    HWND edit_exes_ = nullptr;
    std::vector<std::string> preset_ids_;

    HWND combo_preset_ = nullptr;
    HWND edit_sens_ = nullptr;
    HWND edit_dz_ = nullptr;
    HWND edit_slow_ = nullptr;
    HWND edit_turbo_ = nullptr;
    HWND edit_longpress_ = nullptr;
    HWND chk_clean_ = nullptr;
    HWND edit_delay_ = nullptr;
    HWND edit_auto_ = nullptr;
    HWND edit_replay_ = nullptr;
    int editing_index_ = -1;
    bool ReadPreset(ProfilePreset& preset);
    HWND edit_save_ = nullptr;
    HWND edit_load_ = nullptr;
    void ShowQuickKeys(const ProfilePreset& preset);
    HWND chk_advance_ = nullptr;
    HWND chk_rumble_ = nullptr;
    HWND chk_osd_ = nullptr;
};

} // namespace galpad
