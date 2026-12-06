#include "Storage.h"
#include "Database.h"
#include "Utils.h"
#include "Hasher.h"
#include <string>

Storage::Storage(const std::wstring& logPath, const std::wstring& dbPath)
    : m_hLogFile(INVALID_HANDLE_VALUE) {
    InitLogFile(logPath);
    m_db = std::make_unique<Database>(dbPath);
    m_db->Init();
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

    LARGE_INTEGER fileSize;
    GetFileSizeEx(hFile, &fileSize);
    CloseHandle(hFile);

    return fileSize.QuadPart;
}

int64_t Storage::GetUnixTimestamp() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);

    // Конвертация FILETIME в Unix timestamp
    // FILETIME = количество 100-наносекундных интервалов с 1 января 1601
    // Unix timestamp = количество секунд с 1 января 1970
    // Разница: 11644473600 секунд
    ULARGE_INTEGER li;
    li.LowPart = ft.dwLowDateTime;
    li.HighPart = ft.dwHighDateTime;

    return (li.QuadPart / 10000000) - 11644473600LL;
}

void Storage::ProcessPendingFiles() {
    auto now = std::chrono::steady_clock::now();

    for (auto it = m_pendingFiles.begin(); it != m_pendingFiles.end(); ) {
        if (now - it->second >= m_debounceDuration) {
            std::wstring absPath = it->first;
            std::wstring hash = Hasher::ComputeSHA256(absPath);

            if (!hash.empty()) {
                // 1. Создаем папки хранения
                CreateDirectoryW(L"storage", nullptr);
                CreateDirectoryW(L"storage/hot", nullptr);

                std::wstring destPath = L"storage/hot\\" + hash + L".bin";
                std::wstring tempPath = destPath + L".tmp";

                // 2. Копируем во временный файл
                if (CopyFileW(absPath.c_str(), tempPath.c_str(), FALSE)) {
                    // 3. Сбрасываем буферы на диск
                    HANDLE hTemp = CreateFileW(
                        tempPath.c_str(),
                        GENERIC_READ,
                        FILE_SHARE_READ,
                        nullptr,
                        OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL,
                        nullptr
                    );

                    if (hTemp != INVALID_HANDLE_VALUE) {
                        FlushFileBuffers(hTemp);
                        CloseHandle(hTemp);

                        // 4. Атомарно переименовываем
                        if (MoveFileExW(tempPath.c_str(), destPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                            // 5. Получаем размер файла
                            int64_t fileSize = GetFileSize(destPath);

                            // 6. Получаем fileId из БД
                            int64_t fileId = m_db->GetOrCreateFileId(absPath);

                            // 7. Получаем Unix timestamp
                            int64_t timestamp = GetUnixTimestamp();

                            // 8. Сохраняем версию в БД (блоб уже на диске!)
                            m_db->SaveVersion(fileId, Utils::WStringToUtf8(hash), fileSize, timestamp);

                            wprintf(L"[STORAGE] %ls -> %ls\n", absPath.c_str(), destPath.c_str());
                            LogEvent(L"SAVED", absPath);
                        }
                        else {
                            wprintf(L"[STORAGE] MoveFileEx failed: %lu\n", GetLastError());
                        }
                    }
                }
                else {
                    wprintf(L"[STORAGE] CopyFile failed: %lu\n", GetLastError());
                }
            }
            it = m_pendingFiles.erase(it);
        }
        else {
            ++it;
        }
    }
}

bool Storage::RestoreVersion(int64_t versionId) {
    // 1. Получаем информацию о версии из БД
    Database::BlobInfo info = m_db->GetVersionInfo(versionId);

    if (info.sha256.empty() || info.filePath.empty()) {
        wprintf(L"[RESTORE] Версия %lld не найдена в БД\n", versionId);
        return false;
    }

    // 2. Формируем путь к блобу
    std::wstring blobPath = L"storage/hot/" + Utils::Utf8ToWString(info.sha256) + L".bin";
    std::wstring destPath = Utils::Utf8ToWString(info.filePath);

    // 3. Проверяем, существует ли блоб
    if (GetFileAttributesW(blobPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wprintf(L"[RESTORE] Блоб не найден: %ls\n", blobPath.c_str());
        return false;
    }

    // 4. Создаём родительскую папку, если её нет
    size_t lastSlash = destPath.find_last_of(L"\\/");
    if (lastSlash != std::wstring::npos) {
        CreateDirectoryW(destPath.substr(0, lastSlash).c_str(), nullptr);
    }

    // 5. Копируем блоб обратно в оригинальный путь
    if (CopyFileW(blobPath.c_str(), destPath.c_str(), FALSE)) {
        wprintf(L"[RESTORE] Восстановлено: %ls (версия %lld)\n", destPath.c_str(), versionId);
        LogEvent(L"RESTORED", destPath);
        return true;
    }
    else {
        DWORD err = GetLastError();
        if (err == ERROR_SHARING_VIOLATION) {
            wprintf(L"[RESTORE] Файл занят другой программой: %ls\n", destPath.c_str());
        }
        else {
            wprintf(L"[RESTORE] Ошибка копирования (код %lu): %ls\n", err, destPath.c_str());
        }
        return false;
    }
}

void Storage::PrintHistory(const std::wstring& filePath) {
    int64_t fileId = m_db->GetFileId(filePath);
    if (fileId == -1) {
        wprintf(L"Файл не найден в базе данных: %ls\n", filePath.c_str());
        return;
    }

    std::vector<VersionInfo> versions = m_db->GetVersions(fileId);
    if (versions.empty()) {
        wprintf(L"История версий пуста для: %ls\n", filePath.c_str());
        return;
    }

    wprintf(L"\nИстория версий для: %ls\n", filePath.c_str());
    wprintf(L"---------------------------------------------------\n");
    wprintf(L"ID\tДата и время\t\tХэш\n");

    for (const auto& v : versions) {
        std::wstring timeStr = Utils::UnixToTimestamp(v.created_at);
        wprintf(L"%lld\t%ls\t%hs\n", v.id, timeStr.c_str(), v.sha256.c_str());
    }
    wprintf(L"---------------------------------------------------\n\n");
}