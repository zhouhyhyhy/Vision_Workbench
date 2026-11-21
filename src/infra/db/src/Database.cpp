#include "infra/db/Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <cstring>
#include <stdexcept>

namespace {
QByteArray embeddingToBlob(const QVector<float>& embedding)
{
    QByteArray blob;
    blob.resize(static_cast<int>(embedding.size() * static_cast<int>(sizeof(float))));
    if (!embedding.isEmpty()) {
        memcpy(blob.data(), embedding.constData(), static_cast<size_t>(blob.size()));
    }
    return blob;
}

QVector<float> blobToEmbedding(const QByteArray& blob)
{
    const int count = blob.size() / static_cast<int>(sizeof(float));
    QVector<float> embedding(count);
    if (count > 0) {
        memcpy(embedding.data(), blob.constData(), static_cast<size_t>(count) * sizeof(float));
    }
    return embedding;
}
}  // namespace

Database::Database(const std::filesystem::path& path)
    : connectionName_(QStringLiteral("vision-main"))
{
    open();
    db_.setDatabaseName(QString::fromStdWString(path.wstring()));
    if (!db_.open()) {
        throw std::runtime_error(db_.lastError().text().toStdString());
    }
    createSchema();
}

Database::~Database()
{
    if (db_.isOpen()) {
        db_.close();
    }
    db_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName_);
}

void Database::open()
{
    if (QSqlDatabase::contains(connectionName_)) {
        db_ = QSqlDatabase::database(connectionName_);
        return;
    }
    db_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
}

void Database::createSchema()
{
    QSqlQuery query(db_);
    const bool ok = query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS recognitions ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "path TEXT NOT NULL,"
        "label TEXT NOT NULL,"
        "score REAL NOT NULL,"
        "embedding BLOB,"
        "created_at TEXT NOT NULL)"));
    if (!ok) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }
}

void Database::insertResult(const RecognitionRecord& record)
{
    QSqlQuery query(db_);
    query.prepare(QStringLiteral(
        "INSERT INTO recognitions(path, label, score, embedding, created_at) "
        "VALUES(:path, :label, :score, :embedding, :created_at)"));
    query.bindValue(QStringLiteral(":path"), record.path);
    query.bindValue(QStringLiteral(":label"), record.label);
    query.bindValue(QStringLiteral(":score"), record.score);
    query.bindValue(QStringLiteral(":embedding"), embeddingToBlob(record.embedding));
    query.bindValue(QStringLiteral(":created_at"),
                    record.createdAt.toString(Qt::ISODate));
    if (!query.exec()) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }
}

QVector<RecognitionRecord> Database::loadAll() const
{
    QSqlQuery query(db_);
    if (!query.exec(QStringLiteral(
            "SELECT id, path, label, score, embedding, created_at "
            "FROM recognitions ORDER BY id DESC"))) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    QVector<RecognitionRecord> records;
    while (query.next()) {
        RecognitionRecord record;
        record.id = query.value(0).toInt();
        record.path = query.value(1).toString();
        record.label = query.value(2).toString();
        record.score = query.value(3).toFloat();
        record.embedding = blobToEmbedding(query.value(4).toByteArray());
        record.createdAt = QDateTime::fromString(query.value(5).toString(), Qt::ISODate);
        records.push_back(record);
    }
    return records;
}
