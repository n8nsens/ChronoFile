#pragma once
#include <string>
#include <vector>
#include <cstdint>

// Общие структуры данных (используются и UI, и Storage)
struct VersionInfo {
    int64_t id = 0;
    std::string sha256;
    int64_t created_at = 0; // Unix timestamp
};

struct WatchFolder {
    int64_t id = 0;
    std::wstring path;
    int64_t addedAt = 0;
};

// Информация о файле для списка в папке
struct DbFileInfo {
    int64_t id = 0;
    std::wstring path;
    int64_t lastModified = 0;
    int versionCount = 0;
    int64_t size = 0;
};

class Database {
public:
    Database(const std::wstring& dbPath);
    ~Database();

    void Init();

    // Файлы
    int64_t GetOrCreateFileId(const std::wstring& path, int64_t folderId = -1);
    int64_t GetFileId(const std::wstring& path);
    void SetFileFolder(int64_t fileId, int64_t folderId);

    // Версии и блобы
    void SaveVersion(int64_t fileId, const std::string& sha256, int64_t size, int64_t timestamp);
    std::vector<VersionInfo> GetVersions(int64_t fileId);

    struct BlobInfo {
        std::string sha256;
        std::string filePath;
        int64_t created_at = 0;
        int64_t size = 0;
    };

    BlobInfo GetVersionInfo(int64_t versionId);
    int64_t GetBlobSize(const std::string& sha256);

    // Папки наблюдения
    void AddWatchFolder(const std::wstring& path);
    void RemoveWatchFolder(int64_t folderId);
    bool UnwatchFolderCascade(int64_t folderId);
    std::vector<WatchFolder> GetAllWatchFolders();
    std::vector<DbFileInfo> GetFilesInFolder(int64_t folderId);
    bool DeleteFileRecord(int64_t fileId);

    // Статистика
    int GetFileCountInFolder(int64_t folderId);
    int64_t GetLastChangeInFolder(int64_t folderId);

private:
    void* m_db = nullptr;
    void ExecSQL(const char* sql);
    void MigrateSchema();
};
