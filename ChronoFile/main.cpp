#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <stdio.h>
#include <thread>
#include "Storage.h"
#include "Monitor.h"

volatile bool g_running = true;

BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_CLOSE_EVENT) {
        g_running = false;
        return TRUE;
    }
    return FALSE;
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
    (void)_setmode(_fileno(stdout), _O_U16TEXT);

    // ОТЛАДКА: выводим все аргументы
    wprintf(L"[DEBUG] argc = %d\n", argc);
    for (int i = 0; i < argc; i++) {
        wprintf(L"[DEBUG] argv[%d] = '%ls'\n", i, argv[i]);
    }

    // Режим восстановления: ChronoFile.exe --restore <version_id>
    if (argc >= 3 && std::wstring(argv[1]) == L"--restore") {
        // ... остальной код
        int64_t versionId = _wtoi64(argv[2]);

        // Получаем абсолютный путь к exe-файлу, чтобы найти БД рядом с ним
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring exeDir(exePath);
        size_t lastSlash = exeDir.find_last_of(L"\\/");
        if (lastSlash != std::wstring::npos) {
            exeDir = exeDir.substr(0, lastSlash);
        }

        std::wstring dbPath = exeDir + L"\\metadata.db";
        std::wstring logPath = exeDir + L"\\logs\\chrono.log";

        wprintf(L"[DEBUG] Восстановление версии %lld из БД: %ls\n", versionId, dbPath.c_str());

        Storage storage(logPath, dbPath);
        if (storage.RestoreVersion(versionId)) {
            wprintf(L"Версия %lld успешно восстановлена.\n", versionId);
        }
        else {
            wprintf(L"Не удалось восстановить версию %lld.\n", versionId);
            return 1;
        }
        return 0;
    }

    // Обычный режим мониторинга
    const wchar_t* watchPath = (argc > 1) ? argv[1] : L"D:\\Kours_SP_3\\Test";

    Storage storage(L"logs\\chrono.log", L"metadata.db");
    Monitor monitor(watchPath, &storage);

    wprintf(L"ChronoFile started. Watching: %ls\n", watchPath);
    wprintf(L"Для восстановления версии: ChronoFile.exe --restore <id>\n\n");

    std::thread monitorThread([&monitor]() {
        monitor.Start();
        });

    while (g_running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    wprintf(L"\nShutting down...\n");
    monitor.Stop();
    monitorThread.join();

    wprintf(L"All resources released. Exit.\n");
    return 0;
}