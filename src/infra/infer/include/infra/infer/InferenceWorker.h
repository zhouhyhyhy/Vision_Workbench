#pragma once

#include "domain/RecognitionRecord.h"

#include <QObject>
#include <QString>
#include <memory>

class ModelEngine;

// Lives in the inference QThread. Never touch widgets from here.
class InferenceWorker : public QObject {
    Q_OBJECT

public:
    explicit InferenceWorker(QObject* parent = nullptr);
    ~InferenceWorker() override;

public slots:
    void initialize();
    void startJob(const QString& path);

signals:
    void initialized();
    void finished(const RecognitionRecord& result);
    void failed(const QString& message);

private:
    std::unique_ptr<ModelEngine> engine_;
};
