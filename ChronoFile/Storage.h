#pragma once
#include <string>
#include <map>
#include <chrono>
#include <mutex>
#include <windows.h>
#include "Database.h"

class Storage {
public:

    Storage(const std::wstring& logPath, Database* db);
    ~Storage();

    void AddPendingFile(const std::wstring& absPath);
    void RemovePendingFile(const std::wstring& absPath);
    void ProcessPendingFiles();
    void LogEvent(const wchar_t* action, const std::wstring& filename);

    bool RestoreVersion(int64_t versionId);


    std::wstring GetBlobPath(const std::string& sha256) const;



    std::wstring MaterializeVersion(int64_t versionId);


    const std::wstring& GetStorageRoot() const { return m_storageRoot; }

private:
    HANDLE m_hLogFile = INVALID_HANDLE_VALUE;
    std::map<std::wstring, std::chrono::steady_clock::time_point> m_pendingFiles;
    std::mutex m_pendingMutex;
    std::mutex m_logMutex;
    const std::chrono::seconds m_debounceDuration{ 2 };
    Database* m_db = nullptr;

    std::wstring m_baseDir;
    std::wstring m_storageRoot;
    std::wstring m_tempRoot;

    bool InitLogFile(const std::wstring& logPath);
    void CloseLogFile();
    void WriteToLog(const std::wstring& msg);

    int64_t GetFileSize(const std::wstring& filePath);
    int64_t GetUnixTimestamp();
    int64_t FindFolderIdForPath(const std::wstring& absPath);

    static std::wstring GetExecutableDir();
};
