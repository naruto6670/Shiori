#pragma once
#include "core/wheel.h"
#include <windows.h>
#include <string>
#include <array>

namespace galpad {
struct PresetCard {
    std::wstring scope, title, hint, footer;
    std::array<std::wstring,6> keys;
    int direction = 0;
    int index = 0;
};
class WheelWindow {
    bool ResizeSurface(int size);
    void FreeSurface();
    HDC surface_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ original_ = nullptr;
    void* pixels_ = nullptr;
    int surface_size_ = 0;
    HWND window_ = nullptr;
    ULONG_PTR token_ = 0;
    uint64_t opened_ = 0, changed_ = 0, last_ = 0;
    Slot previous_ = Slot::None;
    int frame_ = -1;
    int card_index_ = -1;
public:
    WheelWindow() = default;
    WheelWindow(const WheelWindow&) = delete;
    WheelWindow& operator=(const WheelWindow&) = delete;
    ~WheelWindow();
    void Hide();
    void Draw(HWND target, const WheelFrame& state, bool learned, uint64_t now, const PresetCard* card = nullptr);
};
}
