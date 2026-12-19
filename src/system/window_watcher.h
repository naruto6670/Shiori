#pragma once

#include <windows.h>
#include <cstdint>
#include <functional>
#include <string>

namespace galpad {

struct WindowInfo {
    HWND hwnd = nullptr;
    DWORD pid = 0;
    std::string exe_path_utf8;
    std::string exe_name_utf8;
    std::string title_utf8;
    bool elevated = false;
};

class WindowWatcher {
public:
    using ChangeCallback = std::function<void(const WindowInfo&)>;

    WindowWatcher() = default;
    ~WindowWatcher();

    bool Start(ChangeCallback on_change);
    void Stop();

    WindowInfo RefreshCurrent();
    const WindowInfo& CurrentWindow() const { return current_; }
    const WindowInfo& LastExternalWindow() const { return last_external_; }

    static bool IsSelfElevated();
    static bool IsProcessElevated(DWORD pid);
    static bool RestartAsAdmin(HWND owner_hwnd);

private:
    static void CALLBACK WinEventProc(HWINEVENTHOOK hook, DWORD event, HWND hwnd,
                                      LONG idObject, LONG idChild,
                                      DWORD dwEventThread, DWORD dwmsEventTime);
    void OnForegroundChanged(HWND hwnd);
    static WindowInfo InspectWindow(HWND hwnd);

    HWINEVENTHOOK hook_ = nullptr;
    ChangeCallback on_change_;
    WindowInfo current_;
    WindowInfo last_external_;
    static WindowWatcher* s_instance_;
};

} // namespace galpad
