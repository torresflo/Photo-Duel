#pragma once

#include "analysis/PhotoRecord.h"

#include <QList>
#include <QString>

#include <functional>
#include <optional>

struct TrashFailure
{
    qsizetype photoIndex = 0;
    QString reason;
};

struct TrashReport
{
    QList<qsizetype> movedPhotoIndexes;
    QList<TrashFailure> failures;
    qint64 movedBytes = 0;
    bool stopped = false;
};

class TrashOperation
{
public:
    using MoveFunction = std::function<std::optional<QString>(const QString& filePath)>;
    using ProgressFunction = std::function<bool(qsizetype processedCount, qsizetype totalCount)>;

    explicit TrashOperation(MoveFunction moveFile);

    TrashReport run(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                    const ProgressFunction& continueAfterProgress) const;

private:
    MoveFunction m_moveFile;
};
