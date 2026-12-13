#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
#include <vector>

#include "MainWindow.h"
#include "Database.h"
#include "Storage.h"
#include "Constants.h"
#include "Strings.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static std::wstring GetExeDir() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring full(path);
    size_t pos = full.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : full.substr(0, pos);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)nCmdShow;
    (void)pCmdLine;

    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\ChronoFile_SingleInstance");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(ChronoFile::Strings::APP_NAME, nullptr);
        if (existing) {
            PostMessageW(existing, ChronoFile::Const::WM_TRAYICON, 0, WM_LBUTTONDBLCLK);
            ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
        }
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    INITCOMMONCONTROLSEX icex = {};
    icex.dwSize = sizeof(icex);
    icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    try {
        std::wstring base = GetExeDir();
        std::wstring dbPath = base + L"\\metadata.db";
        std::wstring logPath = base + L"\\logs\\chrono.log";

        Database db(dbPath);
        db.Init();

        Storage storage(logPath, &db);

        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argc > 1) {
            for (int i = 1; i < argc; ++i) {
                if (argv[i][0] != L'/' && argv[i][0] != L'-')
                    db.AddWatchFolder(argv[i]);
            }
        }

        MainWindow mainWindow(&db, &storage);
        if (!mainWindow.Create(hInstance)) {
            MessageBoxW(nullptr, L"Ошибка создания главного окна", L"ChronoFile", MB_OK | MB_ICONERROR);
            if (argv) LocalFree(argv);
            if (hMutex) { ReleaseMutex(hMutex); CloseHandle(hMutex); }
            return 1;
        }

        bool background = false;
        if (argc > 1) {
            for (int i = 1; i < argc; ++i) {
                if (argv && (wcscmp(argv[i], L"/background") == 0 || wcscmp(argv[i], L"--background") == 0))
                    background = true;
            }
        }

        if (background) {
            mainWindow.MinimizeToTray();
        }
        else {
            mainWindow.Show();
        }
        mainWindow.RunMessageLoop();

        if (argv) LocalFree(argv);

    }
    catch (const std::exception& ex) {
        MessageBoxA(nullptr, ex.what(), "ChronoFile Error", MB_OK | MB_ICONERROR);
        if (hMutex) { ReleaseMutex(hMutex); CloseHandle(hMutex); }
        return 1;
    }

    if (hMutex) { ReleaseMutex(hMutex); CloseHandle(hMutex); }
    return 0;
}
