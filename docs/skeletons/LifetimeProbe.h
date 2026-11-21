#pragma once

#include <QDebug>
#include <QThread>
#include <atomic>

// 阶段 2：观察对象在哪个线程、什么时候构造 / 析构。
//
// 用法：作为成员放到类里。
//
//   class Foo {
//       LifetimeProbe probe_{"Foo"};
//   };
//
// 注意：只是学习用的探针，不要留在生产代码的热路径里。
class LifetimeProbe {
public:
    explicit LifetimeProbe(const char* tag)
        : tag_(tag)
    {
        const int live = ++liveCount_;
        qDebug().nospace() << "[life] + " << tag_ << " @"
                           << QThread::currentThread()
                           << " live=" << live;
    }

    ~LifetimeProbe()
    {
        const int live = --liveCount_;
        qDebug().nospace() << "[life] - " << tag_ << " @"
                           << QThread::currentThread()
                           << " live=" << live;
    }

    LifetimeProbe(const LifetimeProbe&) = delete;
    LifetimeProbe& operator=(const LifetimeProbe&) = delete;

private:
    const char* tag_;
    static inline std::atomic<int> liveCount_{0};
};
