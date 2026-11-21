#pragma once

#include "domain/RecognitionRecord.h"

#include <QAbstractTableModel>
#include <QVector>

class ImageListModel : public QAbstractTableModel {
    Q_OBJECT

public:
    explicit ImageListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setRecords(QVector<RecognitionRecord> records);
    void prepend(const RecognitionRecord& record);

private:
    QVector<RecognitionRecord> records_;
};
