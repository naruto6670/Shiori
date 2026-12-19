#include "brand/brand.h"
#include "ui/osd_window.h"

#include <algorithm>

namespace galpad {
namespace {
constexpr wchar_t kOsdClassName[] = L"GalPadOsdClass";
constexpr UINT_PTR kTimerFade = 1;
constexpr BYTE kMaxAlpha = 242;
} // namespace

OsdWindow::~OsdWindow() {
    Destroy();
}

bool OsdWindow::Create(HINSTANCE hinst) {
    if (hwnd_) return true;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OsdWindow::WndProc;
    wc.hInstance = hinst;
    wc.lpszClassName = kOsdClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    font_ = CreateFontW(
        -20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI"
    );

    hwnd_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        kOsdClassName,
        L"",
        WS_POPUP,
        0, 0, 260, 48,
        nullptr, nullptr, hinst, this
    );
    return hwnd_ != nullptr;
}

void OsdWindow::Destroy() {
    if (hwnd_) {
        KillTimer(hwnd_, kTimerFade);
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
}

void OsdWindow::ShowToast(const std::wstring& text, UINT duration_ms) {
    if (!hwnd_ || text.empty()) return;
    text_ = text;

    HDC hdc = GetDC(hwnd_);
    HGDIOBJ old_font = font_ ? SelectObject(hdc, font_) : nullptr;
    SIZE sz{};
    GetTextExtentPoint32W(hdc, text_.c_str(), static_cast<int>(text_.size()), &sz);
    if (old_font) SelectObject(hdc, old_font);
    ReleaseDC(hwnd_, hdc);

    int w = std::max(150, static_cast<int>(sz.cx) + 70);
    int h = std::max(44, static_cast<int>(sz.cy) + 20);

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - 24;
    int y = wa.bottom - h - 24;

    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, 16, 16);
    SetWindowRgn(hwnd_, rgn, FALSE);

    alpha_ = kMaxAlpha;
    fading_ = false;
    hide_start_ms_ = GetTickCount64() + duration_ms;

    SetLayeredWindowAttributes(hwnd_, 0, alpha_, LWA_ALPHA);
    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    SetTimer(hwnd_, kTimerFade, 30, nullptr);
}

void OsdWindow::OnPaint() {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);
    RECT rc{};
    GetClientRect(hwnd_, &rc);

    HBRUSH bg = CreateSolidBrush(RGB(255, 247, 237));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    DrawIconEx(hdc,10,(rc.bottom-28)/2,brand::Icon(28),28,28,0,nullptr,DI_NORMAL);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(87, 43, 53));
    HGDIOBJ old_font = font_ ? SelectObject(hdc, font_) : nullptr;
    RECT text_rc{40, 0, rc.right - 12, rc.bottom};
    DrawTextW(hdc, text_.c_str(), -1, &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (old_font) SelectObject(hdc, old_font);

    EndPaint(hwnd_, &ps);
}

void OsdWindow::OnTimer(UINT_PTR id) {
    if (id != kTimerFade) return;
    UINT64 now = GetTickCount64();
    if (!fading_) {
        if (now >= hide_start_ms_) fading_ = true;
        return;
    }
    if (alpha_ <= 24) {
        alpha_ = 0;
        KillTimer(hwnd_, kTimerFade);
        ShowWindow(hwnd_, SW_HIDE);
        return;
    }
    alpha_ = static_cast<BYTE>(alpha_ - 24);
    SetLayeredWindowAttributes(hwnd_, 0, alpha_, LWA_ALPHA);
}

LRESULT CALLBACK OsdWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    OsdWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<OsdWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<OsdWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    switch (msg) {
    case WM_PAINT:
        if (self) {
            self->OnPaint();
            return 0;
        }
        break;
    case WM_TIMER:
        if (self) {
            self->OnTimer(wp);
            return 0;
        }
        break;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace galpad
