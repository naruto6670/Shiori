#pragma once

#include <windows.h>
#include <string>

namespace galpad {

class OsdWindow {
public:
    OsdWindow() = default;
    ~OsdWindow();

    bool Create(HINSTANCE hinst);
    void Destroy();
    void Hide() { if (hwnd_) ShowWindow(hwnd_, SW_HIDE); }
    void ShowToast(const std::wstring& text, UINT duration_ms = 1100);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void OnPaint();
    void OnTimer(UINT_PTR id);

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    std::wstring text_;
    BYTE alpha_ = 0;
    UINT64 hide_start_ms_ = 0;
    bool fading_ = false;
};

} // namespace galpad
