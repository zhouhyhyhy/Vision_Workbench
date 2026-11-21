#pragma once

#include "domain/RecognitionRecord.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <memory>
#include <vector>

class CancelToken;
class InferenceWorker;
class QThread;
class TaskQueue;

// 阶段 4：N 个线程 + 有界队列。
//
// 结构：
//   TaskQueue（主线程提交）
//     -> N 个 Slot { QThread, InferenceWorker, CancelToken }
//     -> 每个 worker finished -> 主线程汇总
//
// 关闭顺序必须是：
//   cancelAll() -> queue.close() -> 每个 thread quit() -> 每个 thread wait()
class WorkerPool : public QObject {
    Q_OBJECT

public:
    explicit WorkerPool(int threadCount, std::size_t queueCapacity,
                        QObject* parent = nullptr);
    ~WorkerPool() override;

    void start();

    // 队列满时返回 false，由上层限流。UI 线程不要阻塞在这里。
    bool submit(const QString& path);

    void cancelAll();
    void shutdown();

signals:
    void taskFinished(const RecognitionRecord& record);
    void taskFailed(const QString& path, const QString& message);
    void progressChanged(int done, int total);

private:
    struct Slot {
        QThread* thread = nullptr;
        InferenceWorker* worker = nullptr;   // 归线程所有，deleteLater
        std::unique_ptr<CancelToken> token;
    };

    std::vector<Slot> slots_;
    std::unique_ptr<TaskQueue> queue_;

    // TODO: 总任务数、完成计数（原子）、是否已关闭、每线程的调度循环怎么退出
};
