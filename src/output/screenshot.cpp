#include "output/screenshot.h"
#include "config/config_store.h"

#include <dwmapi.h>
#include <wincodec.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace galpad {
namespace {

bool EnsureDirectoryExists(const std::wstring& dir) {
    if (dir.empty()) return false;
    DWORD attrs = GetFileAttributesW(dir.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        return true;
    }
    return CreateDirectoryW(dir.c_str(), nullptr) != FALSE || GetLastError() == ERROR_ALREADY_EXISTS;
}

std::wstring BuildUniqueScreenshotPath(const std::wstring& dir, std::wstring& out_name) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t base[128]{};
    std::swprintf(base, 128, L"\x5c4f\x5e55\x622a\x56fe %04d-%02d-%02d %02d%02d%02d",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

    std::wstring clean_dir = dir;
    while (!clean_dir.empty() && (clean_dir.back() == L'\\' || clean_dir.back() == L'/')) {
        if (clean_dir.size() == 3 && clean_dir[1] == L':') break;
        clean_dir.pop_back();
    }

    for (int i = 0; i < 100; ++i) {
        std::wstring name = (i == 0)
            ? (std::wstring(base) + L".png")
            : (std::wstring(base) + L"_" + std::to_wstring(i) + L".png");
        std::wstring full = clean_dir + L"\\" + name;
        if (GetFileAttributesW(full.c_str()) == INVALID_FILE_ATTRIBUTES) {
            out_name = name;
            return full;
        }
    }
    out_name = std::wstring(base) + L".png";
    return clean_dir + L"\\" + out_name;
}

RECT GetCaptureRect(HWND target_hwnd, CaptureTarget target) {
    if (!target_hwnd) target_hwnd = GetForegroundWindow();

    if (target == CaptureTarget::ActiveWindow && target_hwnd && IsWindow(target_hwnd)) {
        RECT rc{};
        if (SUCCEEDED(DwmGetWindowAttribute(target_hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rc, sizeof(rc))) ||
            GetWindowRect(target_hwnd, &rc)) {
            if (rc.right > rc.left && rc.bottom > rc.top) return rc;
        }
    }

    HMONITOR mon = target_hwnd
        ? MonitorFromWindow(target_hwnd, MONITOR_DEFAULTTONEAREST)
        : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {
        return mi.rcMonitor;
    }

    RECT fallback{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    return fallback;
}

bool SaveBgraToPngWic(const std::wstring& path, UINT width, UINT height,
                      const std::vector<BYTE>& bgra, std::string& err) {
    IWICImagingFactory* factory = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&factory));
    if (FAILED(hr) || !factory) {
        err = "WIC factory init failed";
        return false;
    }

    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    bool ok = false;

    do {
        hr = factory->CreateStream(&stream);
        if (FAILED(hr)) break;
        hr = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);
        if (FAILED(hr)) break;
        hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
        if (FAILED(hr)) break;
        hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
        if (FAILED(hr)) break;
        hr = encoder->CreateNewFrame(&frame, &props);
        if (FAILED(hr)) break;
        hr = frame->Initialize(props);
        if (FAILED(hr)) break;
        hr = frame->SetSize(width, height);
        if (FAILED(hr)) break;

        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        hr = frame->SetPixelFormat(&fmt);
        if (FAILED(hr)) break;

        UINT stride = width * 4;
        hr = frame->WritePixels(height, stride, static_cast<UINT>(bgra.size()),
                                const_cast<BYTE*>(bgra.data()));
        if (FAILED(hr)) break;
        hr = frame->Commit();
        if (FAILED(hr)) break;
        hr = encoder->Commit();
        if (FAILED(hr)) break;
        ok = true;
    } while (false);

    if (!ok) err = "PNG encode/write failed";

    if (props) props->Release();
    if (frame) frame->Release();
    if (encoder) encoder->Release();
    if (stream) stream->Release();
    factory->Release();
    return ok;
}

} // namespace

CaptureResult CaptureAndSavePng(HWND target_hwnd,
                                CaptureTarget target,
                                const std::string& save_dir_utf8) {
    CaptureResult res;
    std::wstring dir = Utf8ToWide(save_dir_utf8);
    if (dir.empty()) dir = L"D:\\jietu";
    if (!EnsureDirectoryExists(dir)) {
        res.error_utf8 = "无法创建截图目录";
        return res;
    }

    RECT rc = GetCaptureRect(target_hwnd, target);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) {
        res.error_utf8 = "无效的截图区域";
        return res;
    }

    HDC screen_dc = GetDC(nullptr);
    HDC mem_dc = screen_dc ? CreateCompatibleDC(screen_dc) : nullptr;
    HBITMAP bmp = (screen_dc && mem_dc) ? CreateCompatibleBitmap(screen_dc, w, h) : nullptr;

    if (!screen_dc || !mem_dc || !bmp) {
        if (bmp) DeleteObject(bmp);
        if (mem_dc) DeleteDC(mem_dc);
        if (screen_dc) ReleaseDC(nullptr, screen_dc);
        res.error_utf8 = "创建 GDI 位图失败";
        return res;
    }

    HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);
    BOOL blt_ok = BitBlt(mem_dc, 0, 0, w, h, screen_dc, rc.left, rc.top, SRCCOPY | CAPTUREBLT);
    SelectObject(mem_dc, old_bmp);

    if (!blt_ok) {
        DeleteObject(bmp);
        DeleteDC(mem_dc);
        ReleaseDC(nullptr, screen_dc);
        res.error_utf8 = "BitBlt 捕获屏幕失败";
        return res;
    }

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // top-down DIB
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    std::vector<BYTE> bgra(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    int lines = GetDIBits(mem_dc, bmp, 0, static_cast<UINT>(h), bgra.data(), &bi, DIB_RGB_COLORS);

    DeleteObject(bmp);
    DeleteDC(mem_dc);
    ReleaseDC(nullptr, screen_dc);

    if (lines != h) {
        res.error_utf8 = "读取像素数据失败";
        return res;
    }

    // Ensure opaque alpha channel (BitBlt may leave alpha bytes zeroed on some surfaces)
    for (size_t i = 3; i < bgra.size(); i += 4) {
        bgra[i] = 0xFF;
    }

    std::wstring fname;
    std::wstring full_path = BuildUniqueScreenshotPath(dir, fname);
    if (!SaveBgraToPngWic(full_path, static_cast<UINT>(w), static_cast<UINT>(h), bgra, res.error_utf8)) {
        return res;
    }

    res.ok = true;
    res.file_path = std::move(full_path);
    res.file_name = std::move(fname);
    return res;
}

} // namespace galpad
