#pragma once

#include "domain/RecognitionRecord.h"

#include <QObject>
#include <QString>
#include <memory>
#include "domain/LifetimeProbe.h"

class CancelToken;
class ModelEngine;
enum class WorkState
{
    Idle,//构造完成，engine还没建
    Ready,//可以接任务
    Busy,//正在跑
    Stopping//正在关闭，拒绝新任务
};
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
    void stopped();
private:
    void runJob(const QString& path);
    void enterStopping();

private:
    LifetimeProbe probe_{ "InferenceWorker" };
    CancelToken* token_ = nullptr;           // not owned
    WorkState state_;
    std::unique_ptr<ModelEngine> engine_;    // created / destroyed on the worker thread

};
