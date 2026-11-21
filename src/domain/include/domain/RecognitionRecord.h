#pragma once

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QVector>

struct RecognitionRecord {
    int id = 0;
    QString path;
    QString label;
    float score = 0.0f;
    QVector<float> embedding;
    QDateTime createdAt;
};

Q_DECLARE_METATYPE(RecognitionRecord)
