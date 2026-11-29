# 学习路线：把 Vision Workbench 做成批量识别工具

> 你写代码，这份文档只给目标、接口、验收标准和实验。
> 每个阶段控制在 2~4 小时。卡住时把「现象 + 复现步骤 + 相关代码 + 已尝试」发我。

## 最终形态

做完后这个项目应该能：

- 选一个文件夹，批量识别上百张图
- 4 个 worker 并行，任务队列有上限，内存不随图片数量线性上涨
- 单个 / 全部任务都能在 1 秒内取消
- 推理中关窗口，进程干净退出，没有 `QThread` 警告、没有泄漏
- 跑 200 张后内存回落到基线附近
- `docs/DESIGN.md` 里有一张所有权表、一张线程图、一段关闭时序

三个主题不是分开学的，它们在同一条链上：

| 阶段 | 多线程 | 生命周期 | 内存 |
|---|---|---|---|
| 1 取消 | 事件循环、队列连接、原子标志 | 谁在什么时候读标志 | 取消后及时释放中间结果 |
| 2 关闭 | quit / wait / 超时 | QObject 树、deleteLater、悬空指针 | 析构顺序、连接释放 |
| 3 所有权 | 跨线程传值成本 | RAII、unique_ptr / shared_ptr | 隐式共享、缓存、泄漏检测 |
| 4 线程池 | 生产者消费者、背压 | 池和 worker 的启停 | 有界队列、批量写库 |
| 5 压测 | 吞吐 / 延迟 | 长时间运行稳定性 | 峰值 / 回落 / 句柄 |

## 通用规则

1. 先 `git init`，阶段 0 打 `baseline`，之后每阶段结束打 `stage-1`…`stage-5`。学习项目最值钱的是“改之前长什么样”。
2. 一次只改一个主题。阶段 1 不要顺手重构所有权。
3. 每个阶段结束填 `docs/NOTES.md`：改了什么 / 观察到什么 / 踩的坑 / 还没懂的问题。
4. 先跑实验再改代码。很多结论只有对比才能看见。
5. 不用 `QThread::terminate()`。整条路线里它只作为“兜底并解释代价”出现一次。

---

## 阶段 0：基线与观测（30~60 分钟）

目标：有一个可比较的起点，并学会看线程和内存。

任务：

- [x] 仓库已存在；`baseline` tag 已打在 `8339658`（含原始项目与学习文档）
- [x] 首轮数据：识别 3s、启动后 10 线程 / 8.6 MB / 263 句柄（独立运行）
- [x] 推理中关闭耗时 = 3s（验证 `quit()` 不打断正在执行的槽）
- [x] 隔离实验：原生 `QFileDialog` 把基线抬到 18 线程 / ~635 句柄；推理前后不变
- [x] 空闲关闭耗时 = 32 ms（推理中 3s，差距来自 `wait()` 等当前槽）
- [ ] VS 里打开：调试 → 窗口 → 线程 / 并行堆栈；调试 → 窗口 → 诊断工具
- [ ] 读 `QThread` 文档里的 `start / quit / wait / isRunning / finished`，以及 `QObject::moveToThread`

基线表（已填入 `docs/NOTES.md`，Debug / x64）：

| 指标 | 值 |
|---|---|
| 单张识别耗时 | 3s |
| 线程数（启动 / 开图后 / 识别中） | 10 / 18 / 18（推理不新增线程） |
| 私有字节（启动 / 开图后 / 识别中） | 8.5 MB / ~23.5 MB / 23.5–25.5 MB |
| 句柄数（启动 / 开图后 / 识别中） | 263 / ~635 / 633–639 |
| 关闭窗口耗时（空闲 / 推理中） | 32 ms / 3s |

> 观测工具见文末「工具速查」。

---

## 阶段 1：线程、事件循环、协作式取消

### 要建立的概念

- `QThread` 对象不是线程，它是线程的控制器。对象归属由 **thread affinity** 决定。
- `moveToThread` 改变的是 QObject 的 affinity；之后通过 **QueuedConnection** 投递到它的槽，会在目标线程的事件循环里执行。
- 跨线程 `connect` 默认就是 QueuedConnection，信号参数会被**拷贝**进事件队列。
- `quit()` 只是让事件循环退出，**不会打断正在执行的槽**。当前槽必须自己返回。
- 取消只能协作：标志位 + 定期检查。`terminate()` 会跳过析构，禁止。
- `std::atomic<bool>` 提供跨线程可见性；普通 `bool` 是数据竞争（UB）；`volatile` 不是同步原语。
- Qt 自带一套：`QThread::requestInterruption()` + `isInterruptionRequested()`，可以拿来对比。

### 关键陷阱：不要把 cancel 做成普通槽

跨线程 `connect` 是 QueuedConnection。如果你写：

```cpp
connect(this, &MainWindow::requestCancel, worker_, &InferenceWorker::cancel);
```

`cancel()` 会被排到 `startJob()` **后面**。`startJob` 跑 3 秒，`cancel()` 就等 3 秒才执行——取消永远无效。

正确做法二选一：

1. **共享原子标志**：`CancelToken` 由 `MainWindow` 持有，主线程直接 `token.cancel()`，worker 在自己的循环里轮询。
2. **Qt 自带中断**：主线程 `inferenceThread_.requestInterruption()`，worker 里查 `QThread::currentThread()->isInterruptionRequested()`。

实验 E1 就是让你亲眼看到这个坑。

### 任务

- [x] 1.1 把 `CancelToken`（`docs/skeletons/CancelToken.h`）放进 `src/domain/include/domain/`，`MainWindow` 持有
- [x] 1.2 `ModelEngine::infer` 改成 10 步，每步检查 token；被取消返回 `std::nullopt`（当前 `kStepMs=300` 便于手测）
- [x] 1.2b 验收通过后把 `kStepMs` 改回 80（总时长 800ms）
- [x] 1.3 `InferenceWorker` 增加 `progress(int)` 和 `cancelled()`；检测到取消就发 `cancelled()` 并返回
- [x] 1.4 UI 加 Cancel 按钮；状态机 `Idle → Running → Cancelling → Idle`
- [x] 1.5 取消不弹 `QMessageBox`，只在状态栏显示；取消后恢复 Recognize 按钮
- [x] 1.6 析构改成：`token_.cancel(); inferenceThread_.quit(); inferenceThread_.wait(3000);`，超时 `qWarning`
- [x] 1.7 每个 worker 槽里 `qDebug() << QThread::currentThread() << __func__`（目前在 `progress` 回调里，阶段 2 换 `LifetimeProbe`）

目标接口见 `docs/skeletons/InferenceWorker.stage1.h`。

### 验收

- [x] **A1** 3 秒任务中途点 Cancel：≤150ms 内状态变 `Cancelling`，随后回 `Idle`；表格不新增行；无弹窗
- [x] **A2** 推理中拖动、缩放窗口，不卡顿
- [x] **A3** 推理中直接关窗口：进程退出，无 `QThread: Destroyed while thread is still running`，无崩溃
- [x] **A4** 快速连点 20 次 Recognize / Cancel：无崩溃、无重复行
- [x] **A5** 取消后立刻再点 Recognize：能正常开始并完成（token 已 `reset()`）

### 实验（先做实验，再改代码）

- **E1** 故意把 Cancel 做成 queued 槽连接，点取消，观察任务仍然跑完。解释为什么。（原理结论已写进 `NOTES.md` 阶段 1；实测数值待填）
- **E2** 用 `QThread::requestInterruption()` 重写一版取消，比较代码量和可读性。
- **E3** 把 `std::atomic<bool>` 换成普通 `bool`，Release 下多跑几次。可能“碰巧”还能取消——解释为什么它仍然是 UB。
- **E4** `progress` 每 1ms 发一次，观察 UI 卡顿和事件队列；再改成 50ms 节流。
- **E5** 在 worker 里直接 `statusLabel_->setText(...)`。可能不崩，但解释为什么仍然是错的。

### 思考题

- 为什么 `quit()` 不能让 `msleep` 立刻返回？谁负责让 `startJob` 尽快返回？
- 跨线程信号传 `const QString&`，接收方拿到的是同一个对象吗？
- `Cancelling` 为什么值得是独立状态，而不是直接回 `Idle`？
- `token_` 和 `inferenceThread_` 的成员声明顺序，和析构顺序是什么关系？

### 常见坑

- 用 `terminate()` 代替协作取消
- 在 worker 里碰任何 widget / model
- 用 `volatile` 当同步
- 在取消路径里 `engine_.reset()`，和正在跑的 `infer` 竞争
- 取消后忘记 `reset()`，下一次任务一开始就“已取消”

### 自检

不看文档，能讲清楚：事件循环怎么跑、queued 连接什么时候拷贝参数、为什么 cancel 槽会排队、原子标志和互斥量各自解决什么问题。

---

## 阶段 2：生命周期与关闭协议

### 要建立的概念

- QObject 父子树：parent 析构时 delete children；**有 parent 的对象不能 `moveToThread`**。
- `deleteLater()` 投递 `DeferredDelete` 到对象所在线程；线程结束时 Qt 会处理未决的 DeferredDelete。
- `QPointer` 在对象销毁时自动置空；它**不是线程安全的**，跨线程读写要靠同步（例如 `wait()` 建立的 happens-before）。
- 析构顺序：`~MainWindow` 函数体 → 成员按声明**逆序**销毁 → 基类；子 QObject 由 `~QObject` 删除。
- `QThread` 析构时若仍在运行 → 警告甚至崩溃；必须先 `wait()`。
- 关闭协议：停止接收新任务 → 通知 worker → 等当前任务退出 → join → 释放。
- `wait(ms)` 有返回值；超时后**不能**假设线程已停。`terminate()` 是最后手段，且不安全。

### 任务

- [ ] 2.1 给 `InferenceWorker` 加 `WorkerState { Idle, Ready, Busy, Stopping }`，入口处断言状态
- [ ] 2.2 `worker_` 改成 `QPointer<InferenceWorker>`，线程结束后置空；在注释里写清所有权
- [ ] 2.3 加 `shutdown()`：置 `Stopping`、拒绝新任务、发 `stopped`
- [ ] 2.4 析构 / `closeEvent`：cancel → quit → `wait(2000)` → 超时 `qWarning` + 兜底（写清代价）
- [ ] 2.5 在构造 / 析构里打日志：`qDebug() << this << QThread::currentThread()`
- [ ] 2.6 `closeEvent` 有任务时询问用户；用户取消关闭就 `event->ignore()`
- [ ] 2.7 用 `LifetimeProbe`（`docs/skeletons/LifetimeProbe.h`）记录存活对象数，退出时断言为 0

### 验收

- **A1** 关闭时日志顺序符合预期，能解释每一行
- **A2** 无 `QThread` 警告
- **A3** 3 秒任务中关窗口：≤2.5s 退出，无崩溃
- **A4** 反复启动 / 关闭 10 次（可临时加“重开线程”按钮），存活对象数回到 0

### 实验

- **E1** 去掉 `finished → deleteLater`，用 `LifetimeProbe` 看 worker 泄漏
- **E2** 主线程直接 `delete worker_`，循环压测。可能不报错，但这是跨线程数据竞争——解释风险
- **E3** 不 `wait()` 直接析构 `QThread`，观察 `Destroyed while thread is still running`
- **E4** 在 `startJob` 槽里 `delete this`，观察后果
- **E5** 给 worker 设 parent（`new InferenceWorker(this)`），再 `moveToThread`，读警告
- **E6** 调换 `MainWindow` 成员声明顺序，观察析构顺序变化

### 思考题

- 为什么 `moveToThread` 要求对象没有 parent？
- `deleteLater()` 之后裸指针还能用吗？`QPointer` 呢？
- worker 线程结束时，worker 的 DeferredDelete 谁来处理？
- `wait(2000)` 超时后，程序还能安全退出吗？你会怎么设计兜底？
- `QPointer` 在 worker 线程被置空，主线程 `wait()` 返回后读到 nullptr，同步靠什么？

### 常见坑

- 析构里 emit 信号给已经销毁的对象
- 跨线程用 `delete` 代替 `deleteLater`
- 栈上的 `QThread` 比 `moveToThread` 的对象先死
- QObject 子对象被 parent 带到另一个线程
- `closeEvent` 里 `ignore()` 了，但析构路径仍然强杀

### 自检

能画出这个项目的对象树 + 线程归属图，并标出每个对象的创建线程、销毁线程、由谁触发。

---

## 阶段 3：内存与所有权

### 要建立的概念

- 所有权表达：`unique_ptr` 是默认；`shared_ptr` 只在**真的共享生命周期**时用；裸指针 = 不拥有（用命名或注释说清）。
- Qt 隐式共享：`QString / QVector / QImage` 拷贝是浅拷贝 + 引用计数，写时 detach。跨线程引用计数是原子的，但 detach 时机仍要理解。
- `QImage` 可以在任意线程用；`QPixmap` **只能在 GUI 线程**。
- 跨线程 queued 信号会拷贝参数。传大对象时用值 + `std::move`，减少一次拷贝。
- 容器：`reserve` 预分配；`clear()` 不释放容量，必要时 `squeeze()` 或 swap。
- “内存涨了”有三种：真泄漏、缓存 / 容器增长、碎片 / 句柄。要能区分。
- 工具分工：ASAN 抓越界和 UAF（Windows 上**不抓泄漏**）；CRT 堆 / VS 诊断工具 / Application Verifier 抓泄漏和句柄。

### 任务

- [ ] 3.1 给每个类写一行所有权注释：谁 new、谁 delete、能否跨线程
- [ ] 3.2 `RecognitionRecord` 传递改移动语义；`ImageListModel::prepend` 改成按值 + `std::move`
- [ ] 3.3 预览图用 `QPixmapCache` + 上限（`setCacheLimit`，单位 KB），或自己写 LRU
- [ ] 3.4 加一个临时的“串行跑 200 张”入口（**先不并发**），每 20 张记录私有字节 / 句柄数
- [ ] 3.5 加 ASAN 构建配置，跑一遍；再故意造 3 个错误（UAF、越界、泄漏），看工具各抓到哪些
- [ ] 3.6 Debug 下开 CRT 泄漏检查（见工具速查），退出时看报告

> 阶段 3 故意用串行，是为了让内存变化的因果清楚；阶段 4 再换并发。

### 验收

- **A1** 200 张内存曲线平台化，结束回落到基线 +20% 内
- **A2** ASAN 对我们自己的代码无 report
- **A3** 故意 UAF 能被 ASAN 抓到；故意泄漏能被 CRT / 诊断工具抓到
- **A4** 句柄数稳定，不随图片数量增长

### 实验

- **E1** 用 `static QVector<QImage>` 缓存原图，观察内存单调增长
- **E2** 给 `RecognitionRecord` 加拷贝计数，对比按值 / `const&` / `std::move`
- **E3** `QPixmapCache` 上限设 0 和 64MB，对比内存与预览速度
- **E4** 在 worker 线程 `new QPixmap`，读警告
- **E5** `QVector::clear()` 后打印 `capacity()`，再 `squeeze()` 对比

### 思考题

- 为什么 `shared_ptr` 不该做默认选择？它在这个项目里真正该用在哪？
- 跨线程传一张 `QImage`，到底拷贝了什么？像素数据拷贝了吗？
- 有界队列和内存上限是什么关系？
- “内存一直涨但没泄漏”怎么验证？
- `QPixmapCache` 的 key 用什么？只用路径够吗？

### 常见坑

- 在 worker 里用 `QPixmap` / 任何 widget
- 循环 append 不 `reserve`
- 信号里传大 `QImage` 值，导致每帧拷贝
- 缓存无上限
- 忘记 `QSqlDatabase::removeDatabase`，连接泄漏并伴随 Qt 警告

### 自检

能对项目里每一个 `new`、每一个 `unique_ptr`、每一个裸指针说出“谁拥有、何时释放、在哪个线程”。

---

## 阶段 4：线程池、队列与背压

### 要建立的概念

- 生产者 / 消费者；有界队列；`condition_variable` 必须带谓词等待（防虚假唤醒）。
- 关闭队列：`closed_` 标志 + `notify_all()`，让 push 和 pop 两边都醒。
- 两种池：
  - `QThreadPool + QRunnable`：适合短任务、无状态；
  - N × `QThread + moveToThread`：适合长生命周期对象（例如每个线程一个模型 session）。
- 背压三种策略：阻塞生产者 / 拒绝并让上层限流 / 丢弃。**UI 线程不要阻塞在 push 上**。
- 进度聚合：原子计数 + 节流 emit，不要每个任务都刷 UI。
- 取消传播：池级 token + 清空队列 + 在跑任务协作退出。
- 线程数不是越多越好：CPU 密集接近核数，IO 密集可以更多。

### 任务

- [ ] 4.1 实现 `TaskQueue`（骨架：`docs/skeletons/TaskQueue.h`）
- [ ] 4.2 实现 `WorkerPool`（骨架：`docs/skeletons/WorkerPool.h`）：N 个线程，每线程一个 worker + token
- [ ] 4.3 UI 加 Open folder、进度条、Cancel all
- [ ] 4.4 结果汇总回主线程：DB 批量插入用事务，model 批量更新
- [ ] 4.5 关闭：`cancelAll()` → `queue.close()` → 每线程 `quit()` → 每线程 `wait()`
- [ ] 4.6 用 `QThreadPool` 重写一版（单独分支或 target），写 200 字对比

### 验收

- **A1** 100 张、4 线程，吞吐明显高于单线程（目标 ≥2.5×，取决于机器）
- **A2** 队列上限 8，一次提交 1000 个任务，内存不爆
- **A3** Cancel all ≤1s 生效，未开始的任务被清空
- **A4** 关闭干净，无泄漏、无 QThread 警告
- **A5** 进度条单调、不卡 UI

### 实验

- **E1** 队列改成无上限，塞 10000 个任务，看内存
- **E2** 线程数 1 / 2 / 4 / 8 / 16 测吞吐，找拐点
- **E3** 队列满时“阻塞生产者” vs “返回 false 让 UI 限流”，观察 UI 行为
- **E4** 去掉 `close()` 里的 `notify_all()`，看关闭时怎么卡死
- **E5** 进度每任务 emit vs 每 100ms emit，对比
- **E6** DB 写入放 worker（每线程独立连接）vs 主线程批量事务，比较吞吐和复杂度

### 思考题

- 为什么 `QThreadPool` 不适合“每个任务一个长生命周期模型 session”？
- 有界队列阻塞生产者，什么条件下会死锁？
- `cancelAll()` 时，已经从队列 pop 出来的任务怎么办？
- 线程数超过核数为什么可能更慢？
- 每线程一个 SQLite 连接要注意什么？

### 常见坑

- UI 线程阻塞在 `push`
- `wait` 不带谓词，虚假唤醒后读到空队列
- 关闭时只 `quit` 不 `wait`，对象先于线程销毁
- 每个任务都 `new` 一个 engine，初始化成本吃掉并行收益
- 结果信号直接连到已销毁的 model

### 自检

能画出生产者 → 队列 → N worker → 主线程汇总的数据流，并标出每一处同步点和容量上限。

---

## 阶段 5：压测、复盘、可选真模型

- [ ] 5.1 连续跑 30 分钟批量任务，记录吞吐、P95 延迟、内存峰值、句柄数、线程数
- [ ] 5.2 写 `docs/DESIGN.md`：所有权表、线程图、关闭时序、失败模式
- [ ] 5.3 可选：用 ONNX Runtime 替换 stub，练真实模型的生命周期
  - session 在哪个线程初始化？
  - 每线程一个 session 还是共享？内存差多少？
  - 模型加载失败怎么回滚？
- [ ] 5.4 对照下面的清单自检

### 最终自检清单

- [ ] 能解释每一个线程的创建、运行、退出时机
- [ ] 能解释每一个对象的拥有者和释放时机
- [ ] 能解释取消、关闭、失败三条路径的状态迁移
- [ ] 能说清楚内存峰值出现在哪、为什么，以及怎么压下去
- [ ] 有可重复的压测方法和一组前后对比数据

---

## 工具速查

### 构建

`build.bat` 只负责生成解决方案。编译用 VS，或：

```powershell
$cmake = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake --build build --config Debug
```

### ASAN（抓越界、UAF）

`CMakeLists.txt` 加：

```cmake
option(VW_ENABLE_ASAN "Enable MSVC AddressSanitizer" OFF)
if(VW_ENABLE_ASAN)
    if(NOT MSVC)
        message(FATAL_ERROR "VW_ENABLE_ASAN 只实现了 MSVC")
    endif()
    target_compile_options(vision-workbench PRIVATE /fsanitize=address /Zi)
    target_link_options(vision-workbench PRIVATE /INCREMENTAL:NO)
endif()
```

`CMakePresets.json` 加一个 `build-asan` 的 preset，配置用 `RelWithDebInfo`。
**不要用 Debug**：Debug 默认带 `/RTC1`，和 ASAN 冲突。

运行时要把 ASAN 运行时和 Qt 的 bin 放进 PATH：

```powershell
$msvc = (Get-ChildItem "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC" -Directory |
         Sort-Object Name -Descending | Select-Object -First 1).FullName
$env:PATH = "$msvc\bin\Hostx64\x64;D:\qt\Qt5.14.2\5.14.2\msvc2017_64\bin;$env:PATH"
& ".\build-asan\RelWithDebInfo\vision-workbench.exe"
```

注意：**Windows 上的 MSVC ASAN 不做泄漏检测**。泄漏要用下面的手段。

### 泄漏检测

CRT 堆（Debug，能定位到分配序号）：

```cpp
#if defined(_DEBUG)
#include <crtdbg.h>
#endif

int main(int argc, char* argv[])
{
#if defined(_DEBUG)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif
    // ...
}
```

Qt 的全局对象可能产生噪音，用 `_CrtSetBreakAlloc(块号)` 精确定位，或对比加功能前后的报告。

VS 诊断工具（推荐，噪音小）：调试 → 窗口 → 显示诊断工具 → 操作前后各拍一次快照 → 比较堆大小和对象数。

Application Verifier（Windows SDK 自带）：开启 Leaks / Handles / Heap，能抓句柄和堆破坏。

### 线程与内存观测

- 采样脚本：双击 `tools\sample-threads.bat`，10 秒内点 Recognize，自动打印线程 / 句柄 / 内存并给出 min / max / avg
- VS：线程窗口、并行堆栈、诊断工具快照
- Process Explorer：加列 `Private Bytes`、`Handle Count`、`GDI Objects`
- 任务管理器：线程数、句柄数
- Qt：`qDebug() << QThread::currentThread()`；`QT_LOGGING_RULES` 控制分类日志

---

## 怎么问我

按这个格式发，我不用猜：

```text
阶段：1
现象：点 Cancel 后状态一直是 Cancelling，任务跑完才回 Idle
复现：打开图 → Recognize → 1 秒内点 Cancel
相关代码：MainWindow.cpp 的 connect 和 InferenceWorker::startJob
已尝试：把 token 改成 atomic、加过 qDebug，取消标志确实置位了
期望：150ms 内回 Idle
```
