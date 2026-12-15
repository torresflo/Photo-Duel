#include "comparison/BlinkFinder.h"

QSet<qsizetype> BlinkFinder::photosWithClosedEyes(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                                  const FaceParameters& parameters)
{
    QSet<qsizetype> closed;
    if (!parameters.analyzesFaces || !parameters.flagsClosedEyes)
        return closed;
    for (const qsizetype photoIndex : photoIndexes) {
        if (!photos[photoIndex].faces)
            continue;
        for (const FaceRegion& face : photos[photoIndex].faces->faces) {
            if (hasClosedEyes(face, parameters)) {
                closed.insert(photoIndex);
                break;
            }
        }
    }
    return closed;
}

bool BlinkFinder::hasClosedEyes(const FaceRegion& face, const FaceParameters& parameters)
{
    // Openness is the lid opening over the eye width, so the threshold is a share of the eye width.
    return areEyesVisible(face) && face.eyeOpenness * 100.0 < parameters.closedEyesOpeningPercent;
}

bool BlinkFinder::areEyesVisible(const FaceRegion& face)
{
    // Sunglasses: much darker than the cheeks, or of another hue when mirrored. The mesh guesses the lids behind them.
    return face.eyeBrightness >= minimumVisibleEyeBrightness && face.eyeTint <= maximumVisibleEyeTint;
}
