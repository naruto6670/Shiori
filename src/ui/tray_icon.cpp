#include "ui/tray_icon.h"

#include "brand/brand.h"

namespace galpad {

TrayIcon::~TrayIcon() {
    Destroy();
}

bool TrayIcon::Create(HWND owner_hwnd) {
    Destroy();
    owner_ = owner_hwnd;
    nid_ = {};
    nid_.cbSize = sizeof(nid_);
    nid_.hWnd = owner_;
    nid_.uID = 1;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = WM_GALPAD_TRAY;
    nid_.hIcon = brand::Icon(GetSystemMetrics(SM_CXSMICON),IDI_SHIORI_IDLE);
    wcscpy_s(nid_.szTip, brand::name);
    added_ = Shell_NotifyIconW(NIM_ADD, &nid_) != FALSE;
    return added_;
}

void TrayIcon::Destroy() {
    if (added_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        added_ = false;
    }
    owner_ = nullptr;
}

void TrayIcon::UpdateStatus(TrayStateColor color, const std::wstring& tooltip) {
    if (!added_) return;
    int resource=IDI_SHIORI;
    switch (color) {
    case TrayStateColor::IdleGray: resource=IDI_SHIORI_IDLE; break;
    case TrayStateColor::ActiveRose: break;
    case TrayStateColor::SkipOrange: resource=IDI_SHIORI_SKIP; break;
    case TrayStateColor::Paused: resource=IDI_SHIORI_PAUSE; break;
    }
    nid_.hIcon = brand::Icon(GetSystemMetrics(SM_CXSMICON),resource);
    nid_.uFlags = NIF_ICON | NIF_TIP;
    std::wstring clipped = tooltip.substr(0, 127);
    wcscpy_s(nid_.szTip, clipped.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void TrayIcon::ShowContextMenu(HWND owner_hwnd,
                               RunMode run_mode,
                               const std::wstring& status_line,
                               const std::wstring& last_window_name,
                               bool is_elevated,
                               bool target_elevated_warning) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    const auto heading=std::wstring(brand::name)+L"   ·   "+status_line;
    AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, heading.c_str());
    if (target_elevated_warning && !is_elevated) {
        AppendMenuW(menu, MF_STRING | MF_DISABLED, 0,
                    L"\x26a0 \x76ee\x6807\x7a97\x53e3\x4ee5\x7ba1\x7406\x5458\x8fd0\x884c\xff0c\x8bf7\x63d0\x6743\x91cd\x542f");
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    AppendMenuW(menu, MF_STRING | (run_mode == RunMode::Auto ? MF_CHECKED : 0),
                IDM_MODE_AUTO, L"\x8fd0\x884c\x6a21\x5f0f: \x81ea\x52a8\x907f\x8ba9");
    AppendMenuW(menu, MF_STRING | (run_mode == RunMode::ForceOn ? MF_CHECKED : 0),
                IDM_MODE_FORCE_ON, L"\x8fd0\x884c\x6a21\x5f0f: \x5f3a\x5236\x5f00\x542f");
    AppendMenuW(menu, MF_STRING | (run_mode == RunMode::ForceOff ? MF_CHECKED : 0),
                IDM_MODE_FORCE_OFF, L"\x8fd0\x884c\x6a21\x5f0f: \x5f3a\x5236\x6682\x505c");

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    if (!last_window_name.empty()) {
        std::wstring add_exe = L"\x5c06 " + last_window_name + L" \x52a0\x5165\x767d\x540d\x5355";
        std::wstring add_dir = L"\x5c06 " + last_window_name + L" \x6240\x5728\x76ee\x5f55\x52a0\x5165\x767d\x540d\x5355";
        AppendMenuW(menu, MF_STRING, IDM_ADD_LAST_WINDOW, add_exe.c_str());
        AppendMenuW(menu, MF_STRING, IDM_ADD_LAST_DIR, add_dir.c_str());
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }

    AppendMenuW(menu, MF_STRING, IDM_OPEN_SETTINGS, L"\x6253\x5f00\x4e3b\x754c\x9762...");
    AppendMenuW(menu, MF_STRING, IDM_RELOAD_CONFIG, L"\x91cd\x65b0\x52a0\x8f7d\x914d\x7f6e");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_CONFIG_DIR, L"\x6253\x5f00\x914d\x7f6e\x76ee\x5f55");

    if (!is_elevated) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_RESTART_ADMIN, L"\x4ee5\x7ba1\x7406\x5458\x8eab\x4efd\x91cd\x542f");
    }

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"\x9000\x51fa");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(owner_hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, owner_hwnd, nullptr);
    PostMessageW(owner_hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

} // namespace galpad
