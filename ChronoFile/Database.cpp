#include "Database.h"
#include "sqlite3.h"
#include "Utils.h"
#include <stdexcept>
#include <chrono>

Database::Database(const std::wstring& dbPath) : m_db(nullptr) {
    std::string utf8Path = Utils::WStringToUtf8(dbPath);

    int rc = sqlite3_open_v2(utf8Path.c_str(), (sqlite3**)&m_db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        throw std::runtime_error("Не удалось открыть БД");
    }
}

Database::~Database() {
    if (m_db) {
        sqlite3_close((sqlite3*)m_db);
        m_db = nullptr;
    }
}

void Database::Init() {
    ExecSQL("PRAGMA journal_mode=WAL;");
    ExecSQL("PRAGMA foreign_keys=ON;");
    ExecSQL("PRAGMA busy_timeout=5000;");

    const char* schema =
        "CREATE TABLE IF NOT EXISTS watch_folders ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  path TEXT UNIQUE NOT NULL,"
        "  added_at INTEGER NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS files ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  path TEXT UNIQUE NOT NULL,"
        "  folder_id INTEGER REFERENCES watch_folders(id) ON DELETE SET NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS blobs ("
        "  sha256 TEXT PRIMARY KEY,"
        "  size INTEGER NOT NULL,"
        "  ref_count INTEGER NOT NULL DEFAULT 1"
        ");"
        "CREATE TABLE IF NOT EXISTS versions ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  file_id INTEGER NOT NULL,"
        "  blob_sha256 TEXT NOT NULL,"
        "  created_at INTEGER NOT NULL,"
        "  FOREIGN KEY (file_id) REFERENCES files(id) ON DELETE CASCADE,"
        "  FOREIGN KEY (blob_sha256) REFERENCES blobs(sha256) ON DELETE RESTRICT"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_versions_file ON versions(file_id);"
        "CREATE INDEX IF NOT EXISTS idx_files_folder ON files(folder_id);";

    ExecSQL(schema);

    // Миграция: старые БД могли быть созданы без folder_id
    MigrateSchema();
}

void Database::MigrateSchema() {
    // Проверяем наличие колонки folder_id в files
    bool hasFolderId = false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2((sqlite3*)m_db, "PRAGMA table_info(files);", -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char* name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            if (name && std::string(name) == "folder_id") {
                hasFolderId = true;
                break;
            }
        }
        sqlite3_finalize(stmt);
    }

    if (!hasFolderId) {
        // SQLite: ADD COLUMN безопасен для существующих строк (NULL)
        try {
            ExecSQL("ALTER TABLE files ADD COLUMN folder_id INTEGER REFERENCES watch_folders(id) ON DELETE SET NULL;");
        }
        catch (...) {
            // колонка могла появиться параллельно — игнорируем
        }
    }

    // Индекс (IF NOT EXISTS)
    try {
        ExecSQL("CREATE INDEX IF NOT EXISTS idx_files_folder ON files(folder_id);");
        ExecSQL("CREATE INDEX IF NOT EXISTS idx_versions_file ON versions(file_id);");
    }
    catch (...) {
    }
}

void Database::ExecSQL(const char* sql) {
    char* errMsg = nullptr;
    int rc = sqlite3_exec((sqlite3*)m_db, sql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::string msg = errMsg ? errMsg : "SQL error";
        sqlite3_free(errMsg);
        throw std::runtime_error(msg);
    }
}

int64_t Database::GetOrCreateFileId(const std::wstring& path, int64_t folderId) {
    std::string utf8Path = Utils::WStringToUtf8(path);
    sqlite3_stmt* stmt = nullptr;

    const char* selectSql = "SELECT id FROM files WHERE path = ?;";
    sqlite3_prepare_v2((sqlite3*)m_db, selectSql, -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);

    int64_t fileId = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        fileId = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);

    if (fileId == -1) {
        if (folderId >= 0) {
            const char* insertSql = "INSERT INTO files (path, folder_id) VALUES (?, ?);";
            sqlite3_prepare_v2((sqlite3*)m_db, insertSql, -1, &stmt, nullptr);
            sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 2, folderId);
        }
        else {
            const char* insertSql = "INSERT INTO files (path) VALUES (?);";
            sqlite3_prepare_v2((sqlite3*)m_db, insertSql, -1, &stmt, nullptr);
            sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
        }
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        fileId = sqlite3_last_insert_rowid((sqlite3*)m_db);
    }
    else if (folderId >= 0) {
        SetFileFolder(fileId, folderId);
    }

    return fileId;
}

void Database::SetFileFolder(int64_t fileId, int64_t folderId) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "UPDATE files SET folder_id = ? WHERE id = ? AND (folder_id IS NULL OR folder_id != ?);";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, folderId);
    sqlite3_bind_int64(stmt, 2, fileId);
    sqlite3_bind_int64(stmt, 3, folderId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::SaveVersion(int64_t fileId, const std::string& sha256, int64_t size, int64_t timestamp) {
    sqlite3_stmt* stmt = nullptr;

    ExecSQL("BEGIN TRANSACTION;");

    try {
        // Проверяем последнюю версию — не сохраняем дубликат по хэшу
        const char* lastVerSql =
            "SELECT blob_sha256 FROM versions WHERE file_id = ? ORDER BY created_at DESC LIMIT 1;";
        sqlite3_prepare_v2((sqlite3*)m_db, lastVerSql, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, fileId);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const char* lastHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            if (lastHash && sha256 == lastHash) {
                sqlite3_finalize(stmt);
                ExecSQL("COMMIT;");
                return; // хэш не изменился — версия не нужна
            }
        }
        sqlite3_finalize(stmt);

        // Блоб
        const char* checkBlobSql = "SELECT ref_count FROM blobs WHERE sha256 = ?;";
        sqlite3_prepare_v2((sqlite3*)m_db, checkBlobSql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);

        bool blobExists = (sqlite3_step(stmt) == SQLITE_ROW);
        sqlite3_finalize(stmt);

        if (blobExists) {
            const char* updateBlobSql = "UPDATE blobs SET ref_count = ref_count + 1 WHERE sha256 = ?;";
            sqlite3_prepare_v2((sqlite3*)m_db, updateBlobSql, -1, &stmt, nullptr);
            sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
        }
        else {
            const char* insertBlobSql = "INSERT INTO blobs (sha256, size, ref_count) VALUES (?, ?, 1);";
            sqlite3_prepare_v2((sqlite3*)m_db, insertBlobSql, -1, &stmt, nullptr);
            sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 2, size);
        }
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        // Версия
        const char* insertVersionSql =
            "INSERT INTO versions (file_id, blob_sha256, created_at) VALUES (?, ?, ?);";
        sqlite3_prepare_v2((sqlite3*)m_db, insertVersionSql, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, fileId);
        sqlite3_bind_text(stmt, 2, sha256.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 3, timestamp);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        ExecSQL("COMMIT;");
    }
    catch (...) {
        ExecSQL("ROLLBACK;");
        throw;
    }
}

std::vector<VersionInfo> Database::GetVersions(int64_t fileId) {
    std::vector<VersionInfo> versions;
    sqlite3_stmt* stmt = nullptr;

    const char* sql =
        "SELECT id, blob_sha256, created_at FROM versions WHERE file_id = ? ORDER BY created_at DESC;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, fileId);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        VersionInfo v;
        v.id = sqlite3_column_int64(stmt, 0);
        const char* hash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        v.sha256 = hash ? hash : "";
        v.created_at = sqlite3_column_int64(stmt, 2);
        versions.push_back(v);
    }
    sqlite3_finalize(stmt);
    return versions;
}

Database::BlobInfo Database::GetVersionInfo(int64_t versionId) {
    BlobInfo info;
    sqlite3_stmt* stmt = nullptr;

    const char* sql =
        "SELECT v.blob_sha256, f.path, v.created_at, b.size "
        "FROM versions v "
        "JOIN files f ON v.file_id = f.id "
        "LEFT JOIN blobs b ON v.blob_sha256 = b.sha256 "
        "WHERE v.id = ?;";

    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, versionId);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* hash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        const char* path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        info.sha256 = hash ? hash : "";
        info.filePath = path ? path : "";
        info.created_at = sqlite3_column_int64(stmt, 2);
        info.size = sqlite3_column_int64(stmt, 3);
    }
    sqlite3_finalize(stmt);
    return info;
}

int64_t Database::GetBlobSize(const std::string& sha256) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT size FROM blobs WHERE sha256 = ?;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);

    int64_t size = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        size = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return size;
}

int64_t Database::GetFileId(const std::wstring& path) {
    std::string utf8Path = Utils::WStringToUtf8(path);
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id FROM files WHERE path = ?;";

    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);

    int64_t fileId = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        fileId = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return fileId;
}

void Database::AddWatchFolder(const std::wstring& path) {
    std::string utf8Path = Utils::WStringToUtf8(path);
    int64_t timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    sqlite3_stmt* stmt = nullptr;
    const char* sql = "INSERT OR IGNORE INTO watch_folders (path, added_at) VALUES (?, ?);";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, timestamp);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::RemoveWatchFolder(int64_t folderId) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "DELETE FROM watch_folders WHERE id = ?;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, folderId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<WatchFolder> Database::GetAllWatchFolders() {
    std::vector<WatchFolder> folders;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id, path, added_at FROM watch_folders ORDER BY added_at DESC;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        WatchFolder folder;
        folder.id = sqlite3_column_int64(stmt, 0);
        const char* path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        folder.path = path ? Utils::Utf8ToWString(path) : L"";
        folder.addedAt = sqlite3_column_int64(stmt, 2);
        folders.push_back(folder);
    }
    sqlite3_finalize(stmt);
    return folders;
}

std::vector<DbFileInfo> Database::GetFilesInFolder(int64_t folderId) {
    std::vector<DbFileInfo> files;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT f.id, f.path, MAX(v.created_at), COUNT(v.id), "
        "  (SELECT b.size FROM versions v2 "
        "   JOIN blobs b ON v2.blob_sha256 = b.sha256 "
        "   WHERE v2.file_id = f.id ORDER BY v2.created_at DESC LIMIT 1) "
        "FROM files f "
        "LEFT JOIN versions v ON f.id = v.file_id "
        "WHERE f.folder_id = ? "
        "GROUP BY f.id "
        "ORDER BY f.path;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, folderId);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        DbFileInfo file;
        file.id = sqlite3_column_int64(stmt, 0);
        const char* path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        file.path = path ? Utils::Utf8ToWString(path) : L"";
        file.lastModified = sqlite3_column_int64(stmt, 2);
        file.versionCount = sqlite3_column_int(stmt, 3);
        file.size = sqlite3_column_int64(stmt, 4);
        files.push_back(file);
    }
    sqlite3_finalize(stmt);
    return files;
}

int Database::GetFileCountInFolder(int64_t folderId) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT COUNT(*) FROM files WHERE folder_id = ?;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, folderId);
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return count;
}

int64_t Database::GetLastChangeInFolder(int64_t folderId) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT MAX(v.created_at) FROM versions v "
        "JOIN files f ON v.file_id = f.id WHERE f.folder_id = ?;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, folderId);
    int64_t ts = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        ts = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return ts;
}

bool Database::DeleteFileRecord(int64_t fileId) {
    if (fileId < 0) return false;
    sqlite3_stmt* stmt = nullptr;

    ExecSQL("BEGIN TRANSACTION;");
    try {
        const char* sel = "SELECT blob_sha256 FROM versions WHERE file_id = ?;";
        sqlite3_prepare_v2((sqlite3*)m_db, sel, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, fileId);
        std::vector<std::string> hashes;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char* h = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            if (h) hashes.push_back(h);
        }
        sqlite3_finalize(stmt);

        const char* delV = "DELETE FROM versions WHERE file_id = ?;";
        sqlite3_prepare_v2((sqlite3*)m_db, delV, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, fileId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        const char* delF = "DELETE FROM files WHERE id = ?;";
        sqlite3_prepare_v2((sqlite3*)m_db, delF, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, fileId);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        for (const auto& sha : hashes) {
            const char* dec = "UPDATE blobs SET ref_count = ref_count - 1 WHERE sha256 = ?;";
            sqlite3_prepare_v2((sqlite3*)m_db, dec, -1, &stmt, nullptr);
            sqlite3_bind_text(stmt, 1, sha.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);

            const char* purge = "DELETE FROM blobs WHERE sha256 = ? AND ref_count <= 0;";
            sqlite3_prepare_v2((sqlite3*)m_db, purge, -1, &stmt, nullptr);
            sqlite3_bind_text(stmt, 1, sha.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }

        ExecSQL("COMMIT;");
        return true;
    }
    catch (...) {
        ExecSQL("ROLLBACK;");
        return false;
    }
}

bool Database::UnwatchFolderCascade(int64_t folderId) {
    if (folderId < 0) return false;
    auto files = GetFilesInFolder(folderId);
    for (const auto& f : files)
        DeleteFileRecord(f.id);
    RemoveWatchFolder(folderId);
    return true;
}
