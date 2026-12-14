#pragma once

#include "analysis/PhotoRecord.h"
#include "faces/FaceParameters.h"

#include <QList>
#include <QSet>

class BlinkFinder
{
public:
    static constexpr double maximumClosedOpenness = 0.2;
    static constexpr double minimumVisibleEyeBrightness = 0.32;
    static constexpr double maximumVisibleEyeTint = 0.15;

    static QSet<qsizetype> photosWithClosedEyes(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                                const FaceParameters& parameters = {});
    static bool areEyesVisible(const FaceRegion& face);

private:
    static constexpr double maximumMatchDistancePerFaceWidth = 0.5;

    static bool hasClosedEyes(const FaceRegion& face, const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                              double maximumOpennessRatio);
    static std::optional<FaceRegion> sameFace(const FaceRegion& face, const FaceAnalysis& other);
};
