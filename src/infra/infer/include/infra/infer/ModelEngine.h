#pragma once

#include "domain/RecognitionRecord.h"

#include <QImage>
#include <QString>

// Owns the model session. Construct and destroy on the inference thread.
// Stage 0 returns a fake label so the UI/thread/DB path can be learned first.
class ModelEngine {
public:
    ModelEngine();
    ModelEngine(const ModelEngine&) = delete;
    ModelEngine& operator=(const ModelEngine&) = delete;
    ~ModelEngine();

    RecognitionRecord infer(const QString& path, const QImage& image) const;
};
