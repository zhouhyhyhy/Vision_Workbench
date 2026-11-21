#pragma once

#include "domain/RecognitionRecord.h"

#include <QObject>
#include <QString>
#include <memory>

class CancelToken;
class ModelEngine;

// 阶段 1 的目标接口。对照你现在的 InferenceWorker.h 改。
//
// 关键点：cancel 不是槽。取消标志由主线程直接置位，
// worker 在自己的循环里轮询。原因见 LEARNING_PATH 阶段 1 的“关键陷阱”。
class InferenceWorker : public QObject {
    Q_OBJECT

public:
    // token 不归 worker 所有，必须比 worker 活得久。
    explicit InferenceWorker(CancelToken* token, QObject* parent = nullptr);
    ~InferenceWorker() override;

public slots:
    void initialize();
    void startJob(const QString& path);

signals:
    void initialized();
    void progress(int percent);               // 0..100
    void finished(const RecognitionRecord& result);
    void cancelled();                         // 取消是正常结果，不是 failed
    void failed(const QString& message);

private:
    CancelToken* token_ = nullptr;            // 不拥有
    std::unique_ptr<ModelEngine> engine_;     // 只在 worker 线程构造 / 销毁
};

// ModelEngine 目标签名（阶段 1）：
//
//   std::optional<RecognitionRecord> infer(
//       const QString& path,
//       const QImage& image,
//       const CancelToken& token,
//       const std::function<void(int)>& onProgress);
//
// 返回 std::nullopt 表示被取消。
// onProgress 在 worker 线程里被调用，不要在里面碰 widget。
