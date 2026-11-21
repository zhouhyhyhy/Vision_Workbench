#include "infra/infer/ModelEngine.h"

#include <QDateTime>
#include <QThread>

ModelEngine::ModelEngine() = default;

ModelEngine::~ModelEngine() = default;

RecognitionRecord ModelEngine::infer(const QString& path, const QImage& image) const
{
    // Fake work: later replace with Ort::Session::Run on this thread.
    QThread::msleep(800);

    RecognitionRecord record;
    record.path = path;
    record.label = image.isNull() ? QStringLiteral("unknown") : QStringLiteral("stub-object");
    record.score = 0.42f;
    record.embedding = {0.1f, 0.2f, 0.3f};
    record.createdAt = QDateTime::currentDateTimeUtc();
    return record;
}
