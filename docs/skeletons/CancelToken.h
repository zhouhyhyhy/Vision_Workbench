#pragma once

#include <atomic>

// 阶段 1：跨线程取消标志。
//
// 约定：
//   - 主线程调用 cancel() / reset()
//   - worker 线程只调用 isCancelled()
//   - 不拥有 QObject，也不碰 UI
//
// 生命周期：token 必须比 worker 活得久。
// 在 MainWindow 里把它声明在线程成员之前，析构时线程先停。
class CancelToken {
public:
    // release 保证“cancel 之前的写入”对随后读到取消的线程可见。
    void cancel() noexcept { flag_.store(true, std::memory_order_release); }

    // acquire 与上面的 release 配对。
    bool isCancelled() const noexcept { return flag_.load(std::memory_order_acquire); }

    // 复用同一个 token 开始下一批任务时调用。
    void reset() noexcept { flag_.store(false, std::memory_order_release); }

private:
    std::atomic<bool> flag_{false};
};
