#include "app/app_controller.h"

#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <cstring>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR lpCmdLine, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT com_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    bool is_elevated_relaunch = (lpCmdLine && std::wcsstr(lpCmdLine, L"--elevated-relaunch") != nullptr);
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\GalPadSingleInstanceMutex");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!is_elevated_relaunch) {
            CloseHandle(mutex);
            return 0;
        }
        // Wait briefly for the previous non-elevated instance to exit during admin relaunch
        WaitForSingleObject(mutex, 3000);
    }

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    galpad::AppController app;
    int exit_code = 0;
    if (app.Initialize(hInstance)) {
        exit_code = app.RunMessageLoop();
        app.Shutdown();
    } else {
        exit_code = 1;
    }

    if (mutex) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    if (SUCCEEDED(com_hr)) {
        CoUninitialize();
    }
    return exit_code;
}
