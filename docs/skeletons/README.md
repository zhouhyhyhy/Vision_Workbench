# 骨架说明

这些文件是接口参考，**不在构建里**。用的时候：

1. 复制到 `src/` 下对应模块，或直接照着改你现有的头文件。
2. 新文件要加进 `CMakeLists.txt` 的 `APP_SOURCES` / `APP_HEADERS`。
3. 带 `TODO` 的地方是留给你实现的；`CancelToken.h` 和 `LifetimeProbe.h` 可以直接用。

| 文件 | 阶段 | 用途 |
|---|---|---|
| `CancelToken.h` | 1 | 跨线程取消标志 |
| `InferenceWorker.stage1.h` | 1 | 目标接口，重点是 cancel 不是槽 |
| `LifetimeProbe.h` | 2 | 打印构造 / 析构顺序和线程 |
| `TaskQueue.h` | 4 | 有界阻塞队列 |
| `WorkerPool.h` | 4 | N 线程 + 队列 + 取消 |
