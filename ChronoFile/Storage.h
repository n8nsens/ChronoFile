#pragma once
#include <string>
#include <map>
#include <chrono>
#include <windows.h>
#include "Database.h"

class Storage {
public:
    // db должен жить дольше Storage
    Storage(const std::wstring& logPath, Database* db);
    ~Storage();

    void AddPendingFile(const std::wstring& absPath);
    void RemovePendingFile(const std::wstring& absPath);
    void ProcessPendingFiles();
    void LogEvent(const wchar_t* action, const std::wstring& filename);

    bool RestoreVersion(int64_t versionId);
    void PrintHistory(const std::wstring& filePath);

    // Путь к блобу по хэшу
    std::wstring GetBlobPath(const std::string& sha256) const;

    // Прочитать содержимое версии во временный файл (для diff/open)
    // Возвращает путь к temp-файлу или пустую строку при ошибке
    std::wstring MaterializeVersion(int64_t versionId);

    // Корень хранилища (абсолютный)
    const std::wstring& GetStorageRoot() const { return m_storageRoot; }

private:
    HANDLE m_hLogFile = INVALID_HANDLE_VALUE;
    std::map<std::wstring, std::chrono::steady_clock::time_point> m_pendingFiles;
    const std::chrono::seconds m_debounceDuration{ 5 };
    Database* m_db = nullptr;

    std::wstring m_baseDir;      // каталог exe
    std::wstring m_storageRoot;  // baseDir\storage\hot
    std::wstring m_tempRoot;     // baseDir\storage\temp

    bool InitLogFile(const std::wstring& logPath);
    void CloseLogFile();
    void WriteToLog(const std::wstring& msg);

    int64_t GetFileSize(const std::wstring& filePath);
    int64_t GetUnixTimestamp();
    int64_t FindFolderIdForPath(const std::wstring& absPath);

    static std::wstring GetExecutableDir();
};
