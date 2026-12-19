#pragma once

#include "core/types.h"
#include <windows.h>
#include <shellapi.h>
#include <string>

namespace galpad {

enum class TrayStateColor {
    IdleGray,
    ActiveRose,
    SkipOrange,
    Paused
};

constexpr UINT WM_GALPAD_TRAY = WM_APP + 101;

enum TrayMenuId : UINT {
    IDM_MODE_AUTO = 1001,
    IDM_MODE_FORCE_ON = 1002,
    IDM_MODE_FORCE_OFF = 1003,
    IDM_ADD_LAST_WINDOW = 1020,
    IDM_ADD_LAST_DIR = 1021,
    IDM_OPEN_SETTINGS = 1030,
    IDM_RELOAD_CONFIG = 1031,
    IDM_OPEN_CONFIG_DIR = 1032,
    IDM_RESTART_ADMIN = 1040,
    IDM_EXIT = 1099
};

class TrayIcon {
public:
    TrayIcon() = default;
    ~TrayIcon();

    bool Create(HWND owner_hwnd);
    void Destroy();
    void UpdateStatus(TrayStateColor color, const std::wstring& tooltip);
    void ShowContextMenu(HWND owner_hwnd,
                         RunMode run_mode,
                         const std::wstring& status_line,
                         const std::wstring& last_window_name,
                         bool is_elevated,
                         bool target_elevated_warning);

private:
    HWND owner_ = nullptr;
    bool added_ = false;
    NOTIFYICONDATAW nid_{};
};

} // namespace galpad
