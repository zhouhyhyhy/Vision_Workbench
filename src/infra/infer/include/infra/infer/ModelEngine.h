#pragma once

#include "domain/CancelToken.h"
#include "domain/RecognitionRecord.h"

#include <QImage>
#include <QString>

#include <functional>
#include <optional>

// Owns the model session. Construct and destroy on the inference thread.
// Stage 0 returns a fake label so the UI/thread/DB path can be learned first.
class ModelEngine {
public:
    ModelEngine();
    ModelEngine(const ModelEngine&) = delete;
    ModelEngine& operator=(const ModelEngine&) = delete;
    ~ModelEngine();

    //RecognitionRecord infer(const QString& path, const QImage& image) const;
	std::optional<RecognitionRecord> infer(
		const QString& path,
		const QImage& image,
		const CancelToken& token,
		const std::function<void(int)>& onProgress);
};
