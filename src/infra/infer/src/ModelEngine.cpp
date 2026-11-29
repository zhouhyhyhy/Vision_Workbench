#include "infra/infer/ModelEngine.h"

#include <QDateTime>
#include <QThread>

namespace {
constexpr int kStepCount = 10;
// Temporarily 300ms so the 3s window is easy to cancel by hand.
// Once cancellation works, change back to 80ms (total 800ms).
constexpr int kStepMs = 80;
}  // namespace

ModelEngine::ModelEngine() = default;

ModelEngine::~ModelEngine() = default;

std::optional<RecognitionRecord> ModelEngine::infer(const QString& path,
                                                    const QImage& image,
                                                    const CancelToken& token,
                                                    const std::function<void(int)>& onProgress)
{
    // Fake work: 10 x 80ms, so cancellation has somewhere to take effect.
    for (int step = 0; step < kStepCount; ++step) {
        if (token.isCancelled()) {
            return std::nullopt;
        }

        QThread::msleep(kStepMs);

        // Check again after sleeping: cancel may arrive during msleep.
        if (token.isCancelled()) {
            return std::nullopt;
        }

        if (onProgress) {
            onProgress((step + 1) * 100 / kStepCount);
        }
    }

    RecognitionRecord record;
    record.path = path;
    record.label = image.isNull() ? QStringLiteral("unknown") : QStringLiteral("stub-object");
    record.score = 0.42f;
    record.embedding = {0.1f, 0.2f, 0.3f};
    record.createdAt = QDateTime::currentDateTimeUtc();
    return record;
}
