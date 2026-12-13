#include "Database.h"
#include "sqlite3.h"
#include "Utils.h"
#include <stdexcept>
#include <chrono>

#include <cstdio>

namespace {
    void LogSql(void* db, const char* ctx) {
        if (!db) return;
        const char* msg = sqlite3_errmsg((sqlite3*)db);
        if (msg) std::fprintf(stderr, "[SQL] %s: %s\n", ctx, msg);
    }

    bool Prepare(void* db, const char* sql, sqlite3_stmt** stmt) {
        *stmt = nullptr;
        int rc = sqlite3_prepare_v2((sqlite3*)db, sql, -1, stmt, nullptr);
        if (rc != SQLITE_OK) {
            LogSql(db, sql);
            *stmt = nullptr;
            return false;
        }
        return true;
    }

    bool StepDone(void* db, sqlite3_stmt* stmt, const char* ctx) {
        if (!stmt) return false;
        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
            LogSql(db, ctx);
            return false;
        }
        return true;
    }
} // namespace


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
    if (!Prepare(m_db, selectSql, &stmt)) return -1;
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);

    int64_t fileId = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        fileId = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);

    if (fileId == -1) {
        if (folderId >= 0) {
            const char* insertSql = "INSERT INTO files (path, folder_id) VALUES (?, ?);";
            if (!Prepare(m_db, insertSql, &stmt)) return -1;
            sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 2, folderId);
        }
        else {
            const char* insertSql = "INSERT INTO files (path) VALUES (?);";
            if (!Prepare(m_db, insertSql, &stmt)) return -1;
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
    if (!Prepare(m_db, sql, &stmt)) return;
    sqlite3_bind_int64(stmt, 1, folderId);
    sqlite3_bind_int64(stmt, 2, fileId);
    sqlite3_bind_int64(stmt, 3, folderId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::SaveVersion(int64_t fileId, const std::string& sha256, int64_t size, int64_t timestamp) {
    if (fileId < 0 || sha256.empty()) return;
    sqlite3_stmt* stmt = nullptr;

    ExecSQL("BEGIN TRANSACTION;");

    const char* lastVerSql =
        "SELECT blob_sha256 FROM versions WHERE file_id = ? ORDER BY created_at DESC LIMIT 1;";
    if (!Prepare(m_db, lastVerSql, &stmt)) {
        ExecSQL("ROLLBACK;");
        return;
    }
    sqlite3_bind_int64(stmt, 1, fileId);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* lastHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (lastHash && sha256 == lastHash) {
            sqlite3_finalize(stmt);
            ExecSQL("COMMIT;");
            return;
        }
    }
    sqlite3_finalize(stmt);
    stmt = nullptr;

    const char* checkBlobSql = "SELECT ref_count FROM blobs WHERE sha256 = ?;";
    if (!Prepare(m_db, checkBlobSql, &stmt)) {
        ExecSQL("ROLLBACK;");
        return;
    }
    sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
    bool blobExists = (sqlite3_step(stmt) == SQLITE_ROW);
    sqlite3_finalize(stmt);
    stmt = nullptr;

    if (blobExists) {
        const char* updateBlobSql = "UPDATE blobs SET ref_count = ref_count + 1 WHERE sha256 = ?;";
        if (!Prepare(m_db, updateBlobSql, &stmt)) {
            ExecSQL("ROLLBACK;");
            return;
        }
        sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
        if (!StepDone(m_db, stmt, "update blob ref")) {
            sqlite3_finalize(stmt);
            ExecSQL("ROLLBACK;");
            return;
        }
        sqlite3_finalize(stmt);
    }
    else {
        const char* insertBlobSql = "INSERT INTO blobs (sha256, size, ref_count) VALUES (?, ?, 1);";
        if (!Prepare(m_db, insertBlobSql, &stmt)) {
            ExecSQL("ROLLBACK;");
            return;
        }
        sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, size);
        if (!StepDone(m_db, stmt, "insert blob")) {
            sqlite3_finalize(stmt);
            ExecSQL("ROLLBACK;");
            return;
        }
        sqlite3_finalize(stmt);
    }
    stmt = nullptr;

    const char* insertVersionSql =
        "INSERT INTO versions (file_id, blob_sha256, created_at) VALUES (?, ?, ?);";
    if (!Prepare(m_db, insertVersionSql, &stmt)) {
        ExecSQL("ROLLBACK;");
        return;
    }
    sqlite3_bind_int64(stmt, 1, fileId);
    sqlite3_bind_text(stmt, 2, sha256.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, timestamp);
    if (!StepDone(m_db, stmt, "insert version")) {
        sqlite3_finalize(stmt);
        ExecSQL("ROLLBACK;");
        return;
    }
    sqlite3_finalize(stmt);

    ExecSQL("COMMIT;");
}

void Database::AddWatchFolder(const std::wstring& path) {
    std::string utf8Path = Utils::WStringToUtf8(path);
    int64_t timestamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    sqlite3_stmt* stmt = nullptr;
    const char* sql = "INSERT OR IGNORE INTO watch_folders (path, added_at) VALUES (?, ?);";
    if (!Prepare(m_db, sql, &stmt)) return;
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, timestamp);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void Database::RemoveWatchFolder(int64_t folderId) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "DELETE FROM watch_folders WHERE id = ?;";
    if (!Prepare(m_db, sql, &stmt)) return;
    sqlite3_bind_int64(stmt, 1, folderId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<WatchFolder> Database::GetAllWatchFolders() {
    std::vector<WatchFolder> folders;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id, path, added_at FROM watch_folders ORDER BY added_at DESC;";
    if (!Prepare(m_db, sql, &stmt)) return {};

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
    if (!Prepare(m_db, sql, &stmt)) return {};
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
    if (!Prepare(m_db, sql, &stmt)) return 0;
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
    if (!Prepare(m_db, sql, &stmt)) return 0;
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

    const char* sel = "SELECT blob_sha256 FROM versions WHERE file_id = ?;";
    if (!Prepare(m_db, sel, &stmt)) {
        ExecSQL("ROLLBACK;");
        return false;
    }
    sqlite3_bind_int64(stmt, 1, fileId);
    std::vector<std::string> hashes;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* h = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (h) hashes.push_back(h);
    }
    sqlite3_finalize(stmt);
    stmt = nullptr;

    const char* delV = "DELETE FROM versions WHERE file_id = ?;";
    if (!Prepare(m_db, delV, &stmt)) {
        ExecSQL("ROLLBACK;");
        return false;
    }
    sqlite3_bind_int64(stmt, 1, fileId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    stmt = nullptr;

    const char* delF = "DELETE FROM files WHERE id = ?;";
    if (!Prepare(m_db, delF, &stmt)) {
        ExecSQL("ROLLBACK;");
        return false;
    }
    sqlite3_bind_int64(stmt, 1, fileId);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    stmt = nullptr;

    for (const auto& sha : hashes) {
        const char* dec = "UPDATE blobs SET ref_count = ref_count - 1 WHERE sha256 = ?;";
        if (!Prepare(m_db, dec, &stmt)) {
            ExecSQL("ROLLBACK;");
            return false;
        }
        sqlite3_bind_text(stmt, 1, sha.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        stmt = nullptr;

        const char* purge = "DELETE FROM blobs WHERE sha256 = ? AND ref_count <= 0;";
        if (!Prepare(m_db, purge, &stmt)) {
            ExecSQL("ROLLBACK;");
            return false;
        }
        sqlite3_bind_text(stmt, 1, sha.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        stmt = nullptr;
    }

    ExecSQL("COMMIT;");
    return true;
}


bool Database::UnwatchFolderCascade(int64_t folderId) {
    if (folderId < 0) return false;
    auto files = GetFilesInFolder(folderId);
    for (const auto& f : files)
        DeleteFileRecord(f.id);
    RemoveWatchFolder(folderId);
    return true;
}

int64_t Database::GetFileId(const std::wstring& path) {
    std::string utf8Path = Utils::WStringToUtf8(path);
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT id FROM files WHERE path = ?;";
    if (!Prepare(m_db, sql, &stmt)) return -1;
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
    int64_t id = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        id = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return id;
}

std::vector<VersionInfo> Database::GetVersions(int64_t fileId) {
    std::vector<VersionInfo> versions;
    if (fileId < 0) return versions;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT id, blob_sha256, created_at FROM versions "
        "WHERE file_id = ? ORDER BY created_at DESC;";
    if (!Prepare(m_db, sql, &stmt)) return versions;
    sqlite3_bind_int64(stmt, 1, fileId);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        VersionInfo v;
        v.id = sqlite3_column_int64(stmt, 0);
        const char* sha = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        if (sha) v.sha256 = sha;
        v.created_at = sqlite3_column_int64(stmt, 2);
        versions.push_back(v);
    }
    sqlite3_finalize(stmt);
    return versions;
}

Database::BlobInfo Database::GetVersionInfo(int64_t versionId) {
    BlobInfo info;
    if (versionId < 0) return info;
    sqlite3_stmt* stmt = nullptr;
    const char* sql =
        "SELECT v.blob_sha256, f.path, v.created_at, b.size "
        "FROM versions v "
        "JOIN files f ON v.file_id = f.id "
        "LEFT JOIN blobs b ON v.blob_sha256 = b.sha256 "
        "WHERE v.id = ?;";
    if (!Prepare(m_db, sql, &stmt)) return info;
    sqlite3_bind_int64(stmt, 1, versionId);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* sha = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (sha) info.sha256 = sha;
        const char* path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        if (path) info.filePath = path;
        info.created_at = sqlite3_column_int64(stmt, 2);
        info.size = sqlite3_column_int64(stmt, 3);
    }
    sqlite3_finalize(stmt);
    return info;
}

int64_t Database::GetBlobSize(const std::string& sha256) {
    if (sha256.empty()) return 0;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT size FROM blobs WHERE sha256 = ?;";
    if (!Prepare(m_db, sql, &stmt)) return 0;
    sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
    int64_t size = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        size = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return size;
}
