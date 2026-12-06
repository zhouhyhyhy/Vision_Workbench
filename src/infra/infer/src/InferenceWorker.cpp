#include "infra/infer/InferenceWorker.h"

#include "domain/CancelToken.h"
#include "infra/infer/ModelEngine.h"

#include <QImage>

#include <exception>
#include <optional>
#include <QThread>
#include<QDebug>

InferenceWorker::InferenceWorker(CancelToken* token, QObject* parent)
    : QObject(parent)
    , token_(token)
    , state_(WorkState::Idle)
{
    // Stage 2.5: who creates the worker, and on which thread.
    // Expectation: main thread, because moveToThread() has not run yet.
    qDebug() << "[worker] ctor" << this << "on" << QThread::currentThread();
}

InferenceWorker::~InferenceWorker()
{
    // Stage 2.5: who destroys the worker.
    // Expectation: the worker thread, because finished -> deleteLater and
    // QThread flushes posted DeferredDelete events before it exits.
    qDebug() << "[worker] dtor" << this << "on" << QThread::currentThread();
}

void InferenceWorker::initialize()
{
    engine_ = std::make_unique<ModelEngine>();
    state_ = WorkState::Ready;
    emit initialized();
}

void InferenceWorker::startJob(const QString& path)
{
	// 新任务还接不接
	if (QThread::currentThread()->isInterruptionRequested())
	{
		enterStopping();
		return;
	}
	if (state_ == WorkState::Stopping)
	{
        qDebug() << "startJob ignored:worker is stopping";
		return;
	}
	if (state_ != WorkState::Ready)
	{
		qDebug() << "startJob ignored:state =" << static_cast<int>(state_);
		return;
	}
	state_ = WorkState::Busy;
	runJob(path);

	// 推理结束，进入ready/stopping
	if (QThread::currentThread()->isInterruptionRequested())
	{
		enterStopping();
	}
	else
	{
		state_ = WorkState::Ready;
	}
   
}

void InferenceWorker::runJob(const QString& path)
{
	if (!engine_) {
		emit failed(QStringLiteral("Model engine is not ready."));
		return;
	}
	if (!token_) {
		emit failed(QStringLiteral("Cancel token is not set."));
		return;
	}
	if (token_->isCancelled()) {
		emit cancelled();
		return;
	}


	QImage image(path);
	if (image.isNull()) {
		emit failed(QStringLiteral("Failed to load image: %1").arg(path));
		return;
	}

	try {
		const std::optional<RecognitionRecord> result = engine_->infer(
			path, image, *token_, [this](int percent) {
				emit progress(percent);
			});

		// Cancel wins if it was requested before the result is delivered.
		if (!result || token_->isCancelled()) {
			emit cancelled();
			return;
		}

		emit finished(*result);
	}
	catch (const std::exception& ex) {
		emit failed(QString::fromUtf8(ex.what()));
	}
}

void InferenceWorker::enterStopping()
{
	if (state_ == WorkState::Stopping) {
		return;                        // 幂等：入口和出口可能都调
	}
	state_ = WorkState::Stopping;
	qDebug() << "worker: entering Stopping";
	emit stopped();
}


