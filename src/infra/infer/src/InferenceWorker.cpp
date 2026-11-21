#include "infra/infer/InferenceWorker.h"

#include "infra/infer/ModelEngine.h"

#include <QImage>
#include <exception>
#include <utility>

InferenceWorker::InferenceWorker(QObject* parent)
    : QObject(parent)
{
}

InferenceWorker::~InferenceWorker() = default;

void InferenceWorker::initialize()
{
    engine_ = std::make_unique<ModelEngine>();
    emit initialized();
}

void InferenceWorker::startJob(const QString& path)
{
    if (!engine_) {
        emit failed(QStringLiteral("Model engine is not ready."));
        return;
    }

    QImage image(path);
    if (image.isNull()) {
        emit failed(QStringLiteral("Failed to load image: %1").arg(path));
        return;
    }

    try {
        const RecognitionRecord result = engine_->infer(path, image);
        emit finished(result);
    } catch (const std::exception& ex) {
        emit failed(QString::fromUtf8(ex.what()));
    }
}
