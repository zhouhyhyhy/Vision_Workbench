#include "ui/MainWindow.h"

#include "infra/db/Database.h"
#include "infra/infer/InferenceWorker.h"
#include "ui/ImageListModel.h"

#include <QAbstractItemView>
#include <QDebug>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QTableView>
#include <QVBoxLayout>
#include <QWidget>
#include <filesystem>
#include <QCloseEvent>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    // Stage 2.5: the window must be created on the main thread.
    qDebug() << "[main] MainWindow ctor" << this << "on" << QThread::currentThread();

    setWindowTitle(QStringLiteral("Vision Workbench"));
    resize(1100, 700);

    const std::filesystem::path dbPath = std::filesystem::current_path() / "data" / "vision.db";
    std::filesystem::create_directories(dbPath.parent_path());
    database_ = std::make_unique<Database>(dbPath);

    setupUi();
    setupInferenceThread();
    model_->setRecords(database_->loadAll());
    setStatus(JobStatus::Idle, QStringLiteral("Open an image to start."));
}

MainWindow::~MainWindow()
{
    // Stage 2.5: still the main thread, and closeEvent may already have run.
    qDebug() << "[main] ~MainWindow" << this << "on" << QThread::currentThread();
    shutdown();   // idempotent: closeEvent may already have called it
    qDebug() << "[main] ~MainWindow done";
}

void MainWindow::setupUi()
{
    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);

    auto* buttons = new QHBoxLayout();
    openButton_ = new QPushButton(QStringLiteral("Open image"), central);
    recognizeButton_ = new QPushButton(QStringLiteral("Recognize"), central);
    cancelButton_ = new QPushButton(QStringLiteral("Cancel"), central);
    buttons->addWidget(openButton_);
    buttons->addWidget(recognizeButton_);
    buttons->addWidget(cancelButton_);
    buttons->addStretch();

    auto* splitter = new QSplitter(Qt::Horizontal, central);
    preview_ = new QLabel(QStringLiteral("No image"), splitter);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumSize(320, 320);
    preview_->setStyleSheet(QStringLiteral("QLabel { background: #222; color: #ddd; }"));

    tableView_ = new QTableView(splitter);
    model_ = new ImageListModel(tableView_);
    tableView_->setModel(model_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView_->horizontalHeader()->setStretchLastSection(true);

    splitter->addWidget(preview_);
    splitter->addWidget(tableView_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);

    root->addLayout(buttons);
    root->addWidget(splitter, 1);
    setCentralWidget(central);

    statusLabel_ = new QLabel(this);
    statusBar()->addWidget(statusLabel_, 1);

    connect(openButton_, &QPushButton::clicked, this, &MainWindow::onOpenImage);
    connect(recognizeButton_, &QPushButton::clicked, this, &MainWindow::onRecognize);
    connect(cancelButton_, &QPushButton::clicked, this, &MainWindow::onCancel);

    updateButtons();
}

void MainWindow::setupInferenceThread()
{
    worker_ = new InferenceWorker(&token_);
    worker_->moveToThread(&inferenceThread_);

    connect(&inferenceThread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(this, &MainWindow::requestInitialize, worker_, &InferenceWorker::initialize);
    connect(this, &MainWindow::requestInference, worker_, &InferenceWorker::startJob);
    connect(worker_, &InferenceWorker::progress, this, &MainWindow::onInferenceProgress);
    connect(worker_, &InferenceWorker::finished, this, &MainWindow::onInferenceFinished);
    connect(worker_, &InferenceWorker::cancelled, this, &MainWindow::onInferenceCancelled);
    connect(worker_, &InferenceWorker::failed, this, &MainWindow::onInferenceFailed);
    connect(worker_, &InferenceWorker::initialized, this, &MainWindow::onWorkerInitialized);

    inferenceThread_.start();
    emit requestInitialize();
}

void MainWindow::onWorkerInitialized()
{
    workerReady_ = true;
    updateButtons();
    setStatus(JobStatus::Idle, currentPath_.isEmpty()
                                   ? QStringLiteral("Open an image to start.")
                                   : currentPath_);
}

void MainWindow::shutdown()
{
    if (shutdownStarted_) {
        return;                     // closeEvent and ~MainWindow both call this
    }
    shutdownStarted_ = true;

    qDebug() << "shutdown: begin";
    token_.cancel();
    inferenceThread_.requestInterruption();
    inferenceThread_.quit();

    if (!inferenceThread_.wait(2000)) {
        qWarning() << "worker did not stop within 2s; falling back to terminate()";
        // Last resort. terminate() kills the thread at an arbitrary instruction:
        // destructors are skipped, locks may stay held, state may be half-written.
        // The alternative is worse here: inferenceThread_ is a value member, so
        // ~QThread would call qFatal() and abort the whole process.
        inferenceThread_.terminate();
        inferenceThread_.wait(500);
    } else {
        qDebug() << "shutdown: worker stopped, worker_ isNull =" << worker_.isNull();
    }
}

void MainWindow::updateButtons()
{
    const bool busy = jobStatus_ == JobStatus::Running
                   || jobStatus_ == JobStatus::Cancelling;

    openButton_->setEnabled(!busy);
    recognizeButton_->setEnabled(workerReady_ && !currentPath_.isEmpty() && !busy);
    cancelButton_->setEnabled(jobStatus_ == JobStatus::Running);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // Ask BEFORE shutdown(): shutdown() cancels the token as its very first
    // step, so asking afterwards would already have cancelled the job even if
    // the user then answers "No".
    const bool busy = jobStatus_ == JobStatus::Running
                   || jobStatus_ == JobStatus::Cancelling;

    if (busy) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this,
            QStringLiteral("Job in progress"),
            QStringLiteral("Inference is still running.\nCancel it and quit?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);   // default No: closing must not cancel by accident

        if (answer != QMessageBox::Yes) {
            qDebug() << "[main] closeEvent: user kept the job running";
            event->ignore();
            return;
        }
        qDebug() << "[main] closeEvent: user chose to cancel and quit";
    }

    shutdown();
    event->accept();
    QMainWindow::closeEvent(event);
}

void MainWindow::onOpenImage()
{
    if (jobStatus_ == JobStatus::Running || jobStatus_ == JobStatus::Cancelling) {
        return;
    }

    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("Open image"),
        {},
        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp)"));
    if (path.isEmpty()) {
        return;
    }
    currentPath_ = path;
    loadPreview(path);
    setStatus(JobStatus::Idle, path);
    updateButtons();
}

void MainWindow::onRecognize()
{
    if (currentPath_.isEmpty() || jobStatus_ == JobStatus::Running
        || jobStatus_ == JobStatus::Cancelling) {
        return;
    }

    // A previous job may have left the token set; start each job clean.
    token_.reset();
    setStatus(JobStatus::Running, QStringLiteral("Inferring on worker thread..."));
    updateButtons();
    emit requestInference(currentPath_);
}

void MainWindow::onCancel()
{
    if (jobStatus_ != JobStatus::Running) {
        return;
    }

    // Direct call on purpose: cancel() only touches an atomic flag.
    // If it were a queued slot it would run after startJob() returns.
    token_.cancel();
    setStatus(JobStatus::Cancelling, QStringLiteral("Waiting for worker to stop..."));
    updateButtons();
}

void MainWindow::onInferenceProgress(int percent)
{
    if (jobStatus_ != JobStatus::Running) {
        return;
    }
    setStatus(JobStatus::Running, QStringLiteral("%1%").arg(percent));
}

void MainWindow::onInferenceFinished(const RecognitionRecord& record)
{
    database_->insertResult(record);
    model_->prepend(record);
    setStatus(JobStatus::Idle, QStringLiteral("Done: %1").arg(record.label));
    updateButtons();
}

void MainWindow::onInferenceCancelled()
{
    setStatus(JobStatus::Idle, QStringLiteral("Cancelled."));
    updateButtons();
}

void MainWindow::onInferenceFailed(const QString& message)
{
    setStatus(JobStatus::Error, message);
    updateButtons();
    QMessageBox::warning(this, QStringLiteral("Inference failed"), message);
}

void MainWindow::loadPreview(const QString& path)
{
    QPixmap pixmap(path);
    if (pixmap.isNull()) {
        preview_->setText(QStringLiteral("Failed to load preview"));
        return;
    }
    preview_->setPixmap(pixmap.scaled(preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void MainWindow::setStatus(JobStatus status, const QString& detail)
{
    jobStatus_ = status;
    const QString text = detail.isEmpty()
                             ? toString(status)
                             : QStringLiteral("%1 | %2").arg(toString(status), detail);
    statusLabel_->setText(text);
}
