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
{
    state_ = WorkState::Idle;
}

InferenceWorker::~InferenceWorker() = default;

void InferenceWorker::initialize()
{
    engine_ = std::make_unique<ModelEngine>();
    state_ = WorkState::Ready;
    emit initialized();
}

void InferenceWorker::startJob(const QString& path)
{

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
	state_ = WorkState::Ready;
   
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
				qDebug() << QThread::currentThread() << __func__;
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


