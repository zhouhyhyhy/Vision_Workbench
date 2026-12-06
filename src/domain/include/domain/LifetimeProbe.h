#pragma once
#include <QDebug>
#include <QThread>
#include <atomic>
class LifetimeProbe {
public:
	explicit LifetimeProbe(const char* tag) : tag_(tag)
	{
		const int live = ++liveCount_;      // ① 构造 +1
		qDebug().nospace() << "[life] + " << tag_
			<< " @" << QThread::currentThread()
			<< " live=" << live;   // ② 谁构造的、哪个线程
	}

	~LifetimeProbe()
	{
		const int live = --liveCount_;      // ③ 析构 -1
		qDebug().nospace() << "[life] - " << tag_
			<< " @" << QThread::currentThread()
			<< " live=" << live;
	}

	LifetimeProbe(const LifetimeProbe&) = delete;     // ④ 禁止拷贝
	LifetimeProbe& operator=(const LifetimeProbe&) = delete;
public:
	static int liveCount() { return liveCount_.load(std::memory_order_relaxed); }

private:
	const char* tag_;
	static inline std::atomic<int> liveCount_{ 0 };     // ⑤ 全程序唯一的一份计数
};