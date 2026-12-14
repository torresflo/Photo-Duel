#pragma once

#include "analysis/PhotoRecord.h"
#include "faces/FaceParameters.h"

#include <QList>

#include <optional>

class BestPhotoPicker
{
public:
    static std::optional<qsizetype> bestPhoto(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                              const FaceParameters& parameters = {});
    static bool comparesFaces(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                              const FaceParameters& parameters = {});
    static std::optional<double> relativeSharpness(const PhotoRecord& photo, const PhotoRecord& best, bool comparesFaces);

private:
    static std::optional<double> sharpness(const PhotoRecord& photo, bool comparesFaces);
};
