#include "ui/ImageListModel.h"

#include <utility>

ImageListModel::ImageListModel(QObject* parent)
    : QAbstractTableModel(parent)
{
}

int ImageListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return records_.size();
}

int ImageListModel::columnCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return 4;
}

QVariant ImageListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || role != Qt::DisplayRole) {
        return {};
    }
    if (index.row() < 0 || index.row() >= records_.size()) {
        return {};
    }

    const RecognitionRecord& record = records_.at(index.row());
    switch (index.column()) {
    case 0:
        return record.path;
    case 1:
        return record.label;
    case 2:
        return QString::number(static_cast<double>(record.score), 'f', 2);
    case 3:
        return record.createdAt.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    default:
        return {};
    }
}

QVariant ImageListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
        return {};
    }
    switch (section) {
    case 0:
        return QStringLiteral("Path");
    case 1:
        return QStringLiteral("Label");
    case 2:
        return QStringLiteral("Score");
    case 3:
        return QStringLiteral("Time");
    default:
        return {};
    }
}

void ImageListModel::setRecords(QVector<RecognitionRecord> records)
{
    beginResetModel();
    records_ = std::move(records);
    endResetModel();
}

void ImageListModel::prepend(const RecognitionRecord& record)
{
    beginInsertRows(QModelIndex(), 0, 0);
    records_.prepend(record);
    endInsertRows();
}
