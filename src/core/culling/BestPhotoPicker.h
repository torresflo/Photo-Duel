#pragma once

#include "analysis/PhotoRecord.h"

#include <QList>

#include <optional>

class BestPhotoPicker
{
public:
    static std::optional<qsizetype> bestPhoto(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes);
    static std::optional<double> relativeSharpness(const QList<PhotoRecord>& photos,
                                                   const QList<qsizetype>& photoIndexes, qsizetype photoIndex);
};
