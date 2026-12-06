#include "Database.h"
#include "sqlite3.h"
#include "Utils.h" // Для WStringToUtf8
#include <stdexcept>

Database::Database(const std::wstring& dbPath) : m_db(nullptr) {
    std::string utf8Path = Utils::WStringToUtf8(dbPath);

    // SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE: открыть или создать
    // SQLITE_OPEN_FULLMUTEX: потокобезопасность (на будущее)
    int rc = sqlite3_open_v2(utf8Path.c_str(), (sqlite3**)&m_db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        throw std::runtime_error("Не удалось открыть БД");
    }
}

Database::~Database() {
    if (m_db) {
        sqlite3_close((sqlite3*)m_db);
    }
}

void Database::Init() {
    ExecSQL("PRAGMA journal_mode=WAL;");
    ExecSQL("PRAGMA foreign_keys=ON;");
    ExecSQL("PRAGMA busy_timeout=5000;");

    const char* schema =
        "CREATE TABLE IF NOT EXISTS files ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  path TEXT UNIQUE NOT NULL"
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
        ");";

    ExecSQL(schema);
}

void Database::ExecSQL(const char* sql) {
    char* errMsg = nullptr;
    int rc = sqlite3_exec((sqlite3*)m_db, sql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        sqlite3_free(errMsg);
        throw std::runtime_error("Ошибка выполнения SQL");
    }
}

int64_t Database::GetOrCreateFileId(const std::wstring& path) {
    std::string utf8Path = Utils::WStringToUtf8(path);
    sqlite3_stmt* stmt = nullptr;

    // Пытаемся найти существующий ID
    const char* selectSql = "SELECT id FROM files WHERE path = ?;";
    sqlite3_prepare_v2((sqlite3*)m_db, selectSql, -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);

    int64_t fileId = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        fileId = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);

    // Если не нашли — создаем
    if (fileId == -1) {
        const char* insertSql = "INSERT INTO files (path) VALUES (?);";
        sqlite3_prepare_v2((sqlite3*)m_db, insertSql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, utf8Path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        fileId = sqlite3_last_insert_rowid((sqlite3*)m_db);
    }

    return fileId;
}

void Database::SaveVersion(int64_t fileId, const std::string& sha256, int64_t size, int64_t timestamp) {
    sqlite3_stmt* stmt = nullptr;

    // Начинаем транзакцию
    ExecSQL("BEGIN TRANSACTION;");

    try {
        // 1. Проверяем, есть ли уже такой блоб
        const char* checkBlobSql = "SELECT ref_count FROM blobs WHERE sha256 = ?;";
        sqlite3_prepare_v2((sqlite3*)m_db, checkBlobSql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);

        bool blobExists = (sqlite3_step(stmt) == SQLITE_ROW);
        sqlite3_finalize(stmt);

        // 2. Обновляем или создаем блоб
        if (blobExists) {
            const char* updateBlobSql = "UPDATE blobs SET ref_count = ref_count + 1 WHERE sha256 = ?;";
            sqlite3_prepare_v2((sqlite3*)m_db, updateBlobSql, -1, &stmt, nullptr);
        }
        else {
            const char* insertBlobSql = "INSERT INTO blobs (sha256, size, ref_count) VALUES (?, ?, 1);";
            sqlite3_prepare_v2((sqlite3*)m_db, insertBlobSql, -1, &stmt, nullptr);
            sqlite3_bind_int64(stmt, 2, size);
        }
        sqlite3_bind_text(stmt, 1, sha256.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        // 3. Создаем запись версии
        const char* insertVersionSql = "INSERT INTO versions (file_id, blob_sha256, created_at) VALUES (?, ?, ?);";
        sqlite3_prepare_v2((sqlite3*)m_db, insertVersionSql, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, fileId);
        sqlite3_bind_text(stmt, 2, sha256.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 3, timestamp);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        // Коммитим транзакцию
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

    const char* sql = "SELECT id, blob_sha256, created_at FROM versions WHERE file_id = ? ORDER BY created_at DESC;";
    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, fileId);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        VersionInfo v;
        v.id = sqlite3_column_int64(stmt, 0);
        v.sha256 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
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
        "SELECT v.blob_sha256, f.path, v.created_at "
        "FROM versions v "
        "JOIN files f ON v.file_id = f.id "
        "WHERE v.id = ?;";

    sqlite3_prepare_v2((sqlite3*)m_db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, versionId);

    int stepResult = sqlite3_step(stmt);
    if (stepResult == SQLITE_ROW) {
        info.sha256 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        info.filePath = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        info.created_at = sqlite3_column_int64(stmt, 2);
    }
    else {
        // Отладка: выводим код результата
        fprintf(stderr, "[DB DEBUG] GetVersionInfo(%lld): sqlite3_step returned %d (SQLITE_ROW=%d, SQLITE_DONE=%d)\n",
            versionId, stepResult, SQLITE_ROW, SQLITE_DONE);
    }

    sqlite3_finalize(stmt);
    return info;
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