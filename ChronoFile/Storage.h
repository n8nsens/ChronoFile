#pragma once
#include <string>
#include <map>
#include <chrono>
#include <memory>
#include <windows.h>

class Database;

class Storage {
public:
    Storage(const std::wstring& logPath, const std::wstring& dbPath);
    ~Storage();

    void AddPendingFile(const std::wstring& absPath);
    void RemovePendingFile(const std::wstring& absPath);
    void ProcessPendingFiles();
    void LogEvent(const wchar_t* action, const std::wstring& filename);

    // Восстанавливает версию по её ID из БД
    bool RestoreVersion(int64_t versionId);
    void PrintHistory(const std::wstring& filePath);

private:
    HANDLE m_hLogFile;
    std::map<std::wstring, std::chrono::steady_clock::time_point> m_pendingFiles;
    const std::chrono::seconds m_debounceDuration{ 5 };
    std::unique_ptr<Database> m_db;

    bool InitLogFile(const std::wstring& logPath);
    void CloseLogFile();
    void WriteToLog(const std::wstring& msg);

    // Вспомогательные функции
    int64_t GetFileSize(const std::wstring& filePath);
    int64_t GetUnixTimestamp();
};