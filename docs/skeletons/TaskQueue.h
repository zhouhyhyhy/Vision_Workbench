#pragma once

#include <QString>

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>

struct Task {
    int id = 0;
    QString path;
};

// 阶段 4：有界阻塞队列。实现写在 .cpp 里。
//
// 实现前先想清楚：
//   - push 在满的时候等哪个条件变量？
//   - pop 在空的时候等哪个条件变量？
//   - close() 之后两个等待方怎么醒？
//   - 虚假唤醒怎么处理？（wait 必须带谓词）
class TaskQueue {
public:
    explicit TaskQueue(std::size_t capacity);

    // 队列满时阻塞。返回 false 表示队列已关闭。
    bool push(Task task);

    // 队列空时阻塞。返回 nullopt 表示队列已关闭且已排空。
    std::optional<Task> pop();

    // 关闭后不再接受 push，所有等待者被唤醒。
    void close();

    // 清空未开始的任务（取消全部时用）。
    void clear();

    std::size_t size() const;

private:
    mutable std::mutex mutex_;
    std::condition_variable notEmpty_;
    std::condition_variable notFull_;
    std::deque<Task> tasks_;
    std::size_t capacity_ = 0;
    bool closed_ = false;
};
