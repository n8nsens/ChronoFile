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
#include "MyersDiff.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

void RunMyersTests() {
    using namespace ChronoFile;
    int passed = 0, failed = 0;

    auto check = [&](const char* name, bool condition) {
        if (condition) {
            wprintf(L"  [OK] %hs\n", name);
            passed++;
        }
        else {
            wprintf(L"  [FAIL] %hs\n", name);
            failed++;
        }
        };

    wprintf(L"\n=== Myers Diff Tests ===\n");

    {
        std::vector<std::wstring> a = { L"hello", L"world" };
        std::vector<std::wstring> b = { L"hello", L"world" };
        auto res = MyersDiff::Compute(a, b);
        check("Identical texts",
            res.status == MyersDiff::Result::Status::OK &&
            res.hunks.size() == 1 &&
            res.hunks[0].type == DiffType::DT_EQUAL);
    }
    {
        std::vector<std::wstring> a = { L"hello", L"world" };
        std::vector<std::wstring> b = { L"hello", L"earth" };
        auto res = MyersDiff::Compute(a, b);
        bool ok = res.status == MyersDiff::Result::Status::OK && res.hunks.size() >= 2;
        check("One changed line", ok);
    }
    {
        std::vector<std::wstring> a = {};
        std::vector<std::wstring> b = { L"hello", L"world" };
        auto res = MyersDiff::Compute(a, b);
        check("Empty old",
            res.status == MyersDiff::Result::Status::OK &&
            res.hunks.size() == 1 &&
            res.hunks[0].type == DiffType::DT_INSERT);
    }
    {
        std::vector<std::wstring> a = { L"hello", L"world" };
        std::vector<std::wstring> b = {};
        auto res = MyersDiff::Compute(a, b);
        check("Empty new",
            res.status == MyersDiff::Result::Status::OK &&
            res.hunks.size() == 1 &&
            res.hunks[0].type == DiffType::DT_DELETE);
    }
    {
        std::vector<std::wstring> a = { L"aaa", L"bbb" };
        std::vector<std::wstring> b = { L"ccc", L"ddd" };
        auto res = MyersDiff::Compute(a, b);
        bool ok = res.status == MyersDiff::Result::Status::OK;
        if (ok) {
            int delCount = 0, insCount = 0;
            for (auto& h : res.hunks) {
                if (h.type == DiffType::DT_DELETE) delCount += h.oldCount;
                if (h.type == DiffType::DT_INSERT) insCount += h.newCount;
            }
            ok = delCount == 2 && insCount == 2;
        }
        check("Completely different", ok);
    }
    {
        std::vector<std::wstring> a = { L"hello", L"world" };
        std::vector<std::wstring> b = { L"hello", L"beautiful", L"world" };
        auto res = MyersDiff::Compute(a, b);
        bool ok = res.status == MyersDiff::Result::Status::OK;
        if (ok) {
            bool hasInsert = false;
            for (auto& h : res.hunks)
                if (h.type == DiffType::DT_INSERT) hasInsert = true;
            ok = hasInsert;
        }
        check("Insert in middle", ok);
    }
    {
        std::vector<std::wstring> a(5001, L"line");
        std::vector<std::wstring> b(5001, L"line");
        auto res = MyersDiff::Compute(a, b);
        check("Too large", res.status == MyersDiff::Result::Status::TOO_LARGE);
    }

    wprintf(L"\nResults: %d passed, %d failed\n\n", passed, failed);
}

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

    AllocConsole();
    FILE* fDummy;
    freopen_s(&fDummy, "CONOUT$", "w", stdout);
    freopen_s(&fDummy, "CONOUT$", "w", stderr);

    RunMyersTests();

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

        // Аргумент командной строки — добавить папку
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argc > 1) {
            db.AddWatchFolder(argv[1]);
        }
        if (argv) LocalFree(argv);

        MainWindow mainWindow(&db, &storage);
        if (!mainWindow.Create(hInstance)) {
            MessageBoxW(nullptr, L"Ошибка создания главного окна", L"ChronoFile", MB_OK | MB_ICONERROR);
            return 1;
        }

        // Мониторы стартуют внутри MainWindow после Create (Reload + Start)
        mainWindow.Show();
        mainWindow.RunMessageLoop();

    }
    catch (const std::exception& ex) {
        MessageBoxA(nullptr, ex.what(), "ChronoFile Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    return 0;
}
