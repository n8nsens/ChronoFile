#include "Storage.h"
#include "Utils.h"
#include "Hasher.h"
#include <string>

std::wstring Storage::GetExecutableDir() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring full(path);
    size_t pos = full.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L".";
    return full.substr(0, pos);
}

Storage::Storage(const std::wstring& logPath, Database* db)
    : m_db(db) {
    m_baseDir = GetExecutableDir();
    m_storageRoot = m_baseDir + L"\\storage\\hot";
    m_tempRoot = m_baseDir + L"\\storage\\temp";

    CreateDirectoryW((m_baseDir + L"\\storage").c_str(), nullptr);
    CreateDirectoryW((m_baseDir + L"\\storage\\hot").c_str(), nullptr);
    CreateDirectoryW((m_baseDir + L"\\storage\\warm").c_str(), nullptr);
    CreateDirectoryW((m_baseDir + L"\\storage\\cold").c_str(), nullptr);
    CreateDirectoryW(m_tempRoot.c_str(), nullptr);
    CreateDirectoryW((m_baseDir + L"\\logs").c_str(), nullptr);

    // logPath может быть относительным — делаем абсолютным
    std::wstring absLog = logPath;
    if (logPath.size() < 2 || logPath[1] != L':') {
        absLog = m_baseDir + L"\\" + logPath;
    }
    InitLogFile(absLog);
}

Storage::~Storage() {
    CloseLogFile();
}

bool Storage::InitLogFile(const std::wstring& logPath) {
    // убедимся что родитель есть
    size_t slash = logPath.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        CreateDirectoryW(logPath.substr(0, slash).c_str(), nullptr);
    }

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

            if (hash.empty()) {
                wprintf(L"[STORAGE] SHA256 failed: %ls\n", absPath.c_str());
            }
            else {
                std::string hashUtf8 = Utils::WStringToUtf8(hash);
                std::wstring destPath = GetBlobPath(hashUtf8);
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
                            wprintf(L"[STORAGE] MoveFileEx failed: %lu for %ls\n", GetLastError(), destPath.c_str());
                            it = m_pendingFiles.erase(it);
                            continue;
                        }
                    }
                    else {
                        wprintf(L"[STORAGE] CopyFile failed: %lu for %ls\n", GetLastError(), absPath.c_str());
                        it = m_pendingFiles.erase(it);
                        continue;
                    }
                }

                int64_t fileSize = GetFileSize(destPath);
                int64_t folderId = FindFolderIdForPath(absPath);
                int64_t fileId = m_db->GetOrCreateFileId(absPath, folderId);
                int64_t timestamp = GetUnixTimestamp();

                m_db->SaveVersion(fileId, hashUtf8, fileSize, timestamp);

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
        CreateDirectoryW(destPath.substr(0, lastSlash).c_str(), nullptr);
    }

    // снимаем read-only у цели, если есть
    SetFileAttributesW(destPath.c_str(), FILE_ATTRIBUTE_NORMAL);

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
    if (!m_db) {
        wprintf(L"[MATERIALIZE] m_db is null\n");
        return L"";
    }

    Database::BlobInfo info = m_db->GetVersionInfo(versionId);
    if (info.sha256.empty()) {
        wprintf(L"[MATERIALIZE] version %lld not in DB\n", versionId);
        return L"";
    }

    std::wstring blobPath = GetBlobPath(info.sha256);
    wprintf(L"[MATERIALIZE] version=%lld sha=%hs path=%ls\n",
        versionId, info.sha256.c_str(), blobPath.c_str());

    if (GetFileAttributesW(blobPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        // fallback: относительный путь (на случай старых блобов в cwd)
        std::wstring alt = L"storage\\hot\\" + Utils::Utf8ToWString(info.sha256) + L".bin";
        wprintf(L"[MATERIALIZE] not found, try alt: %ls\n", alt.c_str());
        if (GetFileAttributesW(alt.c_str()) != INVALID_FILE_ATTRIBUTES) {
            blobPath = alt;
        }
        else {
            wprintf(L"[MATERIALIZE] blob missing\n");
            return L"";
        }
    }

    CreateDirectoryW(m_tempRoot.c_str(), nullptr);

    std::wstring origName = Utils::GetFileName(Utils::Utf8ToWString(info.filePath));
    if (origName.empty()) origName = L"file.bin";
    std::wstring tempPath = m_tempRoot + L"\\v" + std::to_wstring(versionId) + L"_" + origName;

    // если temp уже есть — снимаем атрибуты и перезаписываем
    SetFileAttributesW(tempPath.c_str(), FILE_ATTRIBUTE_NORMAL);
    DeleteFileW(tempPath.c_str());

    if (CopyFileW(blobPath.c_str(), tempPath.c_str(), FALSE)) {
        SetFileAttributesW(tempPath.c_str(), FILE_ATTRIBUTE_READONLY);
        return tempPath;
    }

    wprintf(L"[MATERIALIZE] CopyFile failed: %lu\n", GetLastError());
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
    for (const auto& v : versions) {
        std::wstring timeStr = Utils::UnixToTimestamp(v.created_at);
        wprintf(L"%lld\t%ls\t%hs\n", v.id, timeStr.c_str(), v.sha256.c_str());
    }
}
