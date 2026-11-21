#pragma once

#include "domain/RecognitionRecord.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>
#include <filesystem>

// Owns one main-thread SQLite connection. Do not call from worker threads.
class Database {
public:
    explicit Database(const std::filesystem::path& path);
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) = delete;
    Database& operator=(Database&&) = delete;
    ~Database();

    void insertResult(const RecognitionRecord& record);
    QVector<RecognitionRecord> loadAll() const;

private:
    void open();
    void createSchema();

    QString connectionName_;
    QSqlDatabase db_;
};
