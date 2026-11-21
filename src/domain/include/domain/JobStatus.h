#pragma once

#include <QMetaType>
#include <QString>

enum class JobStatus {
    Idle,
    Running,
    Cancelling,
    Error,
};

inline QString toString(JobStatus status)
{
    switch (status) {
    case JobStatus::Idle:
        return QStringLiteral("Idle");
    case JobStatus::Running:
        return QStringLiteral("Running");
    case JobStatus::Cancelling:
        return QStringLiteral("Cancelling");
    case JobStatus::Error:
        return QStringLiteral("Error");
    }
    return QStringLiteral("Unknown");
}

Q_DECLARE_METATYPE(JobStatus)
