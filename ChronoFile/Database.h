#pragma once
#include <string>
#include <vector>
#include <cstdint>

// Структура для хранения информации о версии
struct VersionInfo {
    int64_t id;
    std::string sha256;
    int64_t created_at; // Unix timestamp
};

class Database {
public:
    Database(const std::wstring& dbPath);
    ~Database();

    // Инициализация БД: создание таблиц, включение WAL и внешних ключей
    void Init();

    // Получить ID файла по пути. Если файла нет в БД — создать и вернуть новый ID.
    int64_t GetOrCreateFileId(const std::wstring& path);

    // Сохранить версию. 
    // ВАЖНО: Физический файл (.bin) уже должен лежать на диске до вызова этого метода!
    void SaveVersion(int64_t fileId, const std::string& sha256, int64_t size, int64_t timestamp);

    // Получить все версии для конкретного файла (для будущего UI)
    std::vector<VersionInfo> GetVersions(int64_t fileId);

    struct BlobInfo {
        std::string sha256;
        std::string filePath;  // оригинальный путь файла
        int64_t created_at;
    };

    BlobInfo GetVersionInfo(int64_t versionId);
    int64_t GetFileId(const std::wstring& path);

private:
    void* m_db; // Указатель на sqlite3 (скрываем C-структуру)

    // Вспомогательный метод для выполнения SQL без возврата данных
    void ExecSQL(const char* sql);
};
