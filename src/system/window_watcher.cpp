#include "system/window_watcher.h"
#include "config/config_store.h"
#include "core/matcher.h"

#include <shellapi.h>

namespace galpad {

WindowWatcher* WindowWatcher::s_instance_ = nullptr;

WindowWatcher::~WindowWatcher() {
    Stop();
}

bool WindowWatcher::IsSelfElevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION elev{};
    DWORD size = 0;
    bool ok = GetTokenInformation(token, TokenElevation, &elev, sizeof(elev), &size) != 0;
    CloseHandle(token);
    return ok && elev.TokenIsElevated != 0;
}

bool WindowWatcher::IsProcessElevated(DWORD pid) {
    if (pid == 0) return false;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) {
        // Access denied while non-elevated commonly indicates higher integrity / elevated target
        return GetLastError() == ERROR_ACCESS_DENIED && !IsSelfElevated();
    }
    HANDLE token = nullptr;
    bool elevated = false;
    if (OpenProcessToken(proc, TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elev{};
        DWORD size = 0;
        if (GetTokenInformation(token, TokenElevation, &elev, sizeof(elev), &size)) {
            elevated = elev.TokenIsElevated != 0;
        }
        CloseHandle(token);
    } else if (GetLastError() == ERROR_ACCESS_DENIED && !IsSelfElevated()) {
        elevated = true;
    }
    CloseHandle(proc);
    return elevated;
}

bool WindowWatcher::RestartAsAdmin(HWND owner_hwnd) {
    wchar_t exe_path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.hwnd = owner_hwnd;
    sei.lpVerb = L"runas";
    sei.lpFile = exe_path;
    sei.lpParameters = L"--elevated-relaunch";
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei) != FALSE;
}

WindowInfo WindowWatcher::InspectWindow(HWND hwnd) {
    WindowInfo info;
    info.hwnd = hwnd;
    if (!hwnd) return info;

    wchar_t title[512]{};
    GetWindowTextW(hwnd, title, 512);
    info.title_utf8 = WideToUtf8(title);

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    info.pid = pid;
    if (pid == 0) return info;

    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (proc) {
        wchar_t path_buf[1024]{};
        DWORD size = 1024;
        if (QueryFullProcessImageNameW(proc, 0, path_buf, &size)) {
            info.exe_path_utf8 = WideToUtf8(std::wstring(path_buf, size));
            info.exe_name_utf8 = ExtractExeNameLower(info.exe_path_utf8);
        }
        CloseHandle(proc);
    }
    info.elevated = IsProcessElevated(pid);
    return info;
}

bool WindowWatcher::Start(ChangeCallback on_change) {
    Stop();
    on_change_ = std::move(on_change);
    s_instance_ = this;
    hook_ = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND,
        EVENT_SYSTEM_FOREGROUND,
        nullptr,
        &WindowWatcher::WinEventProc,
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );
    RefreshCurrent();
    return hook_ != nullptr;
}

void WindowWatcher::Stop() {
    if (hook_) {
        UnhookWinEvent(hook_);
        hook_ = nullptr;
    }
    if (s_instance_ == this) {
        s_instance_ = nullptr;
    }
}

WindowInfo WindowWatcher::RefreshCurrent() {
    HWND fg = GetForegroundWindow();
    OnForegroundChanged(fg);
    return current_;
}

void CALLBACK WindowWatcher::WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd,
                                          LONG idObject, LONG idChild,
                                          DWORD, DWORD) {
    if (!s_instance_) return;
    if (event == EVENT_SYSTEM_FOREGROUND && idObject == OBJID_WINDOW && idChild == CHILDID_SELF) {
        s_instance_->OnForegroundChanged(hwnd);
    }
}

void WindowWatcher::OnForegroundChanged(HWND hwnd) {
    if (!hwnd) return;
    WindowInfo info = InspectWindow(hwnd);
    current_ = info;

    DWORD self_pid = GetCurrentProcessId();
    if (info.pid != 0 && info.pid != self_pid && !info.exe_path_utf8.empty()) {
        std::string name = info.exe_name_utf8;
        if (name != "explorer.exe" && name != "shellexperiencehost.exe" && name != "searchhost.exe") {
            last_external_ = info;
        }
    }

    if (on_change_) on_change_(current_);
}

} // namespace galpad
