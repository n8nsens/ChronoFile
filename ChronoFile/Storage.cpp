#include "Storage.h"
#include "Utils.h"
#include "Hasher.h"
#include <string>

Storage::Storage(const std::wstring& logPath, Database* db)
    : m_db(db) {
    InitLogFile(logPath);
    CreateDirectoryW(L"storage", nullptr);
    CreateDirectoryW(L"storage\\hot", nullptr);
    CreateDirectoryW(L"storage\\warm", nullptr);
    CreateDirectoryW(L"storage\\cold", nullptr);
    CreateDirectoryW(L"storage\\temp", nullptr);
}

Storage::~Storage() {
    CloseLogFile();
}

bool Storage::InitLogFile(const std::wstring& logPath) {
    CreateDirectoryW(L"logs", nullptr);
    bool fileExists = GetFileAttributesW(logPath.c_str()) != INVALID_FILE_ATTRIBUTES;

    m_hLogFile = CreateFileW(
        logPath.c_str(),
        FILE_APPEND_DATA,
        FILE_SHARE_READ,
        nullptr,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (m_hLogFile != INVALID_HANDLE_VALUE && !fileExists) {
        const char bom[] = { (char)0xEF, (char)0xBB, (char)0xBF };
        DWORD bytesWritten;
        WriteFile(m_hLogFile, bom, 3, &bytesWritten, nullptr);
    }

    return m_hLogFile != INVALID_HANDLE_VALUE;
}

void Storage::CloseLogFile() {
    if (m_hLogFile != INVALID_HANDLE_VALUE) {
        CloseHandle(m_hLogFile);
        m_hLogFile = INVALID_HANDLE_VALUE;
    }
}

void Storage::WriteToLog(const std::wstring& msg) {
    if (m_hLogFile == INVALID_HANDLE_VALUE) return;
    std::string msgUtf8 = Utils::WStringToUtf8(msg);
    DWORD bytesWritten;
    WriteFile(m_hLogFile, msgUtf8.c_str(), (DWORD)msgUtf8.length(), &bytesWritten, nullptr);
}

void Storage::LogEvent(const wchar_t* action, const std::wstring& filename) {
    std::wstring msg = Utils::GetTimestamp() + L" " + action + L": " + filename + L"\r\n";
    WriteToLog(msg);
}

void Storage::AddPendingFile(const std::wstring& absPath) {
    m_pendingFiles[absPath] = std::chrono::steady_clock::now();
}

void Storage::RemovePendingFile(const std::wstring& absPath) {
    m_pendingFiles.erase(absPath);
}

int64_t Storage::GetFileSize(const std::wstring& filePath) {
    HANDLE hFile = CreateFileW(
        filePath.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hFile == INVALID_HANDLE_VALUE) return 0;

    LARGE_INTEGER fileSize = {};
    GetFileSizeEx(hFile, &fileSize);
    CloseHandle(hFile);
    return fileSize.QuadPart;
}

int64_t Storage::GetUnixTimestamp() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER li;
    li.LowPart = ft.dwLowDateTime;
    li.HighPart = ft.dwHighDateTime;
    return (li.QuadPart / 10000000ULL) - 11644473600LL;
}

int64_t Storage::FindFolderIdForPath(const std::wstring& absPath) {
    auto folders = m_db->GetAllWatchFolders();
    int64_t bestId = -1;
    size_t bestLen = 0;
    for (const auto& f : folders) {
        if (absPath.size() >= f.path.size() &&
            _wcsnicmp(absPath.c_str(), f.path.c_str(), f.path.size()) == 0 &&
            (absPath.size() == f.path.size() || absPath[f.path.size()] == L'\\' || absPath[f.path.size()] == L'/')) {
            if (f.path.size() > bestLen) {
                bestLen = f.path.size();
                bestId = f.id;
            }
        }
    }
    return bestId;
}

std::wstring Storage::GetBlobPath(const std::string& sha256) const {
    return m_storageRoot + L"\\" + Utils::Utf8ToWString(sha256) + L".bin";
}

void Storage::ProcessPendingFiles() {
    if (!m_db) return;
    auto now = std::chrono::steady_clock::now();

    for (auto it = m_pendingFiles.begin(); it != m_pendingFiles.end(); ) {
        if (now - it->second >= m_debounceDuration) {
            std::wstring absPath = it->first;
            std::wstring hash = Hasher::ComputeSHA256(absPath);

            if (!hash.empty()) {
                std::wstring destPath = GetBlobPath(Utils::WStringToUtf8(hash));
                // если блоб уже есть — не копируем повторно
                bool blobExists = (GetFileAttributesW(destPath.c_str()) != INVALID_FILE_ATTRIBUTES);

                if (!blobExists) {
                    std::wstring tempPath = destPath + L".tmp";
                    if (CopyFileW(absPath.c_str(), tempPath.c_str(), FALSE)) {
                        HANDLE hTemp = CreateFileW(
                            tempPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr
                        );
                        if (hTemp != INVALID_HANDLE_VALUE) {
                            FlushFileBuffers(hTemp);
                            CloseHandle(hTemp);
                        }
                        if (!MoveFileExW(tempPath.c_str(), destPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                            DeleteFileW(tempPath.c_str());
                            wprintf(L"[STORAGE] MoveFileEx failed: %lu\n", GetLastError());
                            it = m_pendingFiles.erase(it);
                            continue;
                        }
                    }
                    else {
                        wprintf(L"[STORAGE] CopyFile failed: %lu\n", GetLastError());
                        it = m_pendingFiles.erase(it);
                        continue;
                    }
                }

                int64_t fileSize = GetFileSize(destPath);
                int64_t folderId = FindFolderIdForPath(absPath);
                int64_t fileId = m_db->GetOrCreateFileId(absPath, folderId);
                int64_t timestamp = GetUnixTimestamp();

                m_db->SaveVersion(fileId, Utils::WStringToUtf8(hash), fileSize, timestamp);

                wprintf(L"[STORAGE] %ls -> %ls\n", absPath.c_str(), destPath.c_str());
                LogEvent(L"SAVED", absPath);
            }
            it = m_pendingFiles.erase(it);
        }
        else {
            ++it;
        }
    }
}

bool Storage::RestoreVersion(int64_t versionId) {
    if (!m_db) return false;

    Database::BlobInfo info = m_db->GetVersionInfo(versionId);
    if (info.sha256.empty() || info.filePath.empty()) {
        wprintf(L"[RESTORE] Версия %lld не найдена\n", versionId);
        return false;
    }

    std::wstring blobPath = GetBlobPath(info.sha256);
    std::wstring destPath = Utils::Utf8ToWString(info.filePath);

    if (GetFileAttributesW(blobPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"[RESTORE] Блоб не найден: %ls\n", blobPath.c_str());
        return false;
    }

    size_t lastSlash = destPath.find_last_of(L"\\/");
    if (lastSlash != std::wstring::npos) {
        // Создаём промежуточные каталоги по возможности
        std::wstring dir = destPath.substr(0, lastSlash);
        CreateDirectoryW(dir.c_str(), nullptr);
    }

    if (CopyFileW(blobPath.c_str(), destPath.c_str(), FALSE)) {
        wprintf(L"[RESTORE] Восстановлено: %ls (версия %lld)\n", destPath.c_str(), versionId);
        LogEvent(L"RESTORED", destPath);
        return true;
    }

    DWORD err = GetLastError();
    if (err == ERROR_SHARING_VIOLATION)
        wprintf(L"[RESTORE] Файл занят: %ls\n", destPath.c_str());
    else
        wprintf(L"[RESTORE] Ошибка %lu: %ls\n", err, destPath.c_str());
    return false;
}

std::wstring Storage::MaterializeVersion(int64_t versionId) {
    if (!m_db) return L"";

    Database::BlobInfo info = m_db->GetVersionInfo(versionId);
    if (info.sha256.empty()) return L"";

    std::wstring blobPath = GetBlobPath(info.sha256);
    if (GetFileAttributesW(blobPath.c_str()) == INVALID_FILE_ATTRIBUTES) return L"";

    std::wstring origName = Utils::GetFileName(Utils::Utf8ToWString(info.filePath));
    std::wstring tempPath = L"storage\\temp\\v" + std::to_wstring(versionId) + L"_" + origName;

    if (CopyFileW(blobPath.c_str(), tempPath.c_str(), FALSE)) {
        // Read-only, чтобы пользователь случайно не сохранил изменения в temp
        SetFileAttributesW(tempPath.c_str(), FILE_ATTRIBUTE_READONLY);
        return tempPath;
    }
    return L"";
}

void Storage::PrintHistory(const std::wstring& filePath) {
    if (!m_db) return;
    int64_t fileId = m_db->GetFileId(filePath);
    if (fileId == -1) {
        wprintf(L"Файл не найден: %ls\n", filePath.c_str());
        return;
    }

    auto versions = m_db->GetVersions(fileId);
    if (versions.empty()) {
        wprintf(L"История пуста: %ls\n", filePath.c_str());
        return;
    }

    wprintf(L"\nИстория: %ls\n", filePath.c_str());
    wprintf(L"---------------------------------------------------\n");
    for (const auto& v : versions) {
        std::wstring timeStr = Utils::UnixToTimestamp(v.created_at);
        wprintf(L"%lld\t%ls\t%hs\n", v.id, timeStr.c_str(), v.sha256.c_str());
    }
    wprintf(L"---------------------------------------------------\n\n");
}
