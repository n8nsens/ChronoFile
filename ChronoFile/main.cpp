#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
#include "MainWindow.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    INITCOMMONCONTROLSEX icex = {};
    icex.dwSize = sizeof(icex);
    icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(pCmdLine, &argc);

    if (argc >= 2 && std::wstring(argv[0]) == L"--restore") {
        int64_t versionId = _wtoi64(argv[1]);
        LocalFree(argv);
        return 0;
    }

    if (argc >= 2 && std::wstring(argv[0]) == L"--history") {
        std::wstring filePath = argv[1];
        LocalFree(argv);
        return 0;
    }

    LocalFree(argv);

    MainWindow mainWindow;
    if (!mainWindow.Create(hInstance)) {
        MessageBoxW(nullptr, L"Ошибка создания главного окна", L"ChronoFile", MB_OK | MB_ICONERROR);
        return 1;
    }

    mainWindow.Show();
    mainWindow.RunMessageLoop();

    return 0;
}