#pragma once

#include "domain/RecognitionRecord.h"

#include <QObject>
#include <QString>
#include <memory>

class CancelToken;
class ModelEngine;

// Lives in the inference QThread. Never touch widgets from here.
class InferenceWorker : public QObject {
    Q_OBJECT

public:
    // token is not owned and must outlive this worker.
    explicit InferenceWorker(CancelToken* token, QObject* parent = nullptr);
    ~InferenceWorker() override;

public slots:
    void initialize();
    void startJob(const QString& path);

signals:
    void initialized();
    void progress(int percent);
    void finished(const RecognitionRecord& result);
    void cancelled();
    void failed(const QString& message);

private:
    CancelToken* token_ = nullptr;           // not owned
    std::unique_ptr<ModelEngine> engine_;    // created / destroyed on the worker thread
};
