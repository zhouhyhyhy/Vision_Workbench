# Vision Workbench

Qt Widgets 学习项目：本地图片识别工作台。当前是可运行空壳——推理是假的（睡眠 800ms 后返回 `stub-object`），用来先学对象树、工作线程和 SQLite。

## 目录

```text
src/
  main.cpp                          QApplication，注册跨线程元类型
  domain/
    include/domain/                 纯数据，不依赖控件（header-only，故 src/ 为空）
  ui/
    include/ui/                     MainWindow.h / ImageListModel.h
    src/                            MainWindow.cpp / ImageListModel.cpp
  infra/db/
    include/infra/db/               Database.h
    src/                            Database.cpp
  infra/infer/
    include/infra/infer/            InferenceWorker.h / ModelEngine.h
    src/                            InferenceWorker.cpp / ModelEngine.cpp
```

目录一律小写；每个模块固定用 `include/`（公共头）和 `src/`（实现）分开。`include/` 下保留模块路径前缀，所以源码里仍写 `#include "ui/MainWindow.h"` 这类带模块名的路径；各模块的 `include/` 根在 `CMakeLists.txt` 中通过 `target_include_directories` 注册。头文件也列入 `add_executable`，否则 AUTOMOC 在头文件离开 .cpp 所在目录后找不到 `Q_OBJECT` 类。

## 所有权约定

- 控件：`QObject` parent-child，例如 `new QPushButton(central)`
- `Database` / `ModelEngine`：C++ RAII，`unique_ptr` 独占
- `InferenceWorker`：无 parent，`moveToThread`，线程 `finished` 时 `deleteLater`
- 跨线程只传 `RecognitionRecord` 信号，worker 里不碰任何 widget

## 构建

本机套件：`D:\qt\Qt5.14.2\5.14.2\msvc2017_64`（Qt 5.14.2，MSVC 2017 64-bit ABI）。

最省事：用 Qt Creator 打开本仓库的 `CMakeLists.txt`，Kit 选 **Desktop Qt 5.14.2 MSVC2017 64bit**，然后 Build。

生成 Visual Studio 解决方案：

```bat
build.bat
```

产物是 `build\vision-workbench.slnx`（VS 2026 解决方案）。用 Visual Studio 打开，配置选 x64 / Release 后编译。

不要用 MinGW 去链这套 `msvc2017_64` 库。

运行后会在当前工作目录创建 `data/vision.db`。

把图片拖不了也没关系：点 **Open image**，再点 **Recognize**。按钮在推理期间会禁用，状态栏应显示 `Running`，约 0.8 秒后表格多一行。

## 学习路线

多线程 / 生命周期 / 内存管理的分阶段任务书见 [`docs/LEARNING_PATH.md`](docs/LEARNING_PATH.md)，接口骨架在 `docs/skeletons/`，笔记模板在 `docs/NOTES.md`。

## 阶段 0 建议你改的三件事

1. 把 `ModelEngine::infer` 里的 `msleep` 改成 3000，确认窗口还能拖动。
2. 试着在 `startJob` 里直接改 `QLabel`——看它为何是错的。
3. 关掉窗口时在 `msleep` 中途退出，确认 `MainWindow` 析构里 `quit()` + `wait()` 不会卡住或崩溃。
