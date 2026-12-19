#pragma once
#include <windows.h>
#include "brand/resources.h"

namespace galpad::brand {
inline constexpr wchar_t name[] = L"栞 Shiori";
inline constexpr wchar_t title[] = L"栞 Shiori · Galgame 手柄映射";

// LR_SHARED returns a process-owned handle, including for the window class icons.
inline HICON Icon(int size, int id=IDI_SHIORI) {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(id),
                                         IMAGE_ICON,size,size,LR_SHARED));
}
}
