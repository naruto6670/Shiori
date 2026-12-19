#pragma once

#include <windows.h>
#include <string>

namespace galpad {

enum class CaptureTarget {
    ActiveMonitor,
    ActiveWindow
};

struct CaptureResult {
    bool ok = false;
    std::wstring file_path;
    std::wstring file_name;
    std::string error_utf8;
};

// Captures ONLY the monitor containing target_hwnd (or only target_hwnd's visible bounds)
// and writes a timestamped PNG directly to save_dir_utf8 (e.g. "D:\jietu\屏幕截图 2026-12-19 180501.png").
CaptureResult CaptureAndSavePng(HWND target_hwnd,
                                CaptureTarget target,
                                const std::string& save_dir_utf8);

} // namespace galpad
