#pragma once

#include "domain/CancelToken.h"
#include "domain/JobStatus.h"

#include <memory>
#include <QMainWindow>
#include <QThread>
#include <QPointer>

class Database;
class ImageListModel;
class InferenceWorker;
class QLabel;
class QPushButton;
class QTableView;
struct RecognitionRecord;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

signals:
    void requestInitialize();
    void requestInference(const QString& path);

protected:
    virtual void closeEvent(QCloseEvent* event);

private slots:
    void onOpenImage();
    void onRecognize();
    void onCancel();
    void onInferenceProgress(int percent);
    void onInferenceFinished(const RecognitionRecord& record);
    void onInferenceCancelled();
    void onInferenceFailed(const QString& message);
    void onWorkerInitialized();
    

private:
    void setupUi();
    void setupInferenceThread();
    void loadPreview(const QString& path);
    void setStatus(JobStatus status, const QString& detail = {});
    void updateButtons();
    void shutdown();
    

    QString currentPath_;
    JobStatus jobStatus_ = JobStatus::Idle;
    bool workerReady_ = false;
    bool shutdownStarted_ = false;

    QLabel* preview_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* openButton_ = nullptr;
    QPushButton* recognizeButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;
    QTableView* tableView_ = nullptr;
    ImageListModel* model_ = nullptr;

    std::unique_ptr<Database> database_;

    // Declared before the thread: members are destroyed in reverse order,
    // so the thread stops before the token it polls goes away.
    CancelToken token_;
    QThread inferenceThread_;
    QPointer<InferenceWorker> worker_ = nullptr;  // parent is nullptr; owned via deleteLater
};
