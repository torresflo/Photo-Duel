#include "comparison/BlinkFinder.h"

#include <QLineF>

QSet<qsizetype> BlinkFinder::photosWithClosedEyes(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                                  const FaceParameters& parameters)
{
    QSet<qsizetype> closed;
    if (!parameters.analyzesFaces || !parameters.flagsClosedEyes)
        return closed;
    const double maximumOpennessRatio = parameters.closedEyesOpeningPercent / 100.0;
    for (const qsizetype photoIndex : photoIndexes) {
        if (!photos[photoIndex].faces)
            continue;
        for (const FaceRegion& face : photos[photoIndex].faces->faces) {
            if (hasClosedEyes(face, photos, photoIndexes, maximumOpennessRatio)) {
                closed.insert(photoIndex);
                break;
            }
        }
    }
    return closed;
}

bool BlinkFinder::areEyesVisible(const FaceRegion& face)
{
    // Sunglasses: much darker than the cheeks, or of another hue when mirrored. The mesh guesses the lids behind them.
    return face.eyeBrightness >= minimumVisibleEyeBrightness && face.eyeTint <= maximumVisibleEyeTint;
}

bool BlinkFinder::hasClosedEyes(const FaceRegion& face, const QList<PhotoRecord>& photos,
                                const QList<qsizetype>& photoIndexes, double maximumOpennessRatio)
{
    // Eyes count as closed against the same face in the other photos of the group: someone who squints
    // or wears sunglasses in every photo is not blinking.
    if (face.eyeOpenness >= maximumClosedOpenness || !areEyesVisible(face))
        return false;
    double widestOpenness = face.eyeOpenness;
    for (const qsizetype photoIndex : photoIndexes) {
        if (!photos[photoIndex].faces)
            continue;
        const std::optional<FaceRegion> other = sameFace(face, *photos[photoIndex].faces);
        if (other && areEyesVisible(*other))
            widestOpenness = std::max(widestOpenness, other->eyeOpenness);
    }
    return face.eyeOpenness < widestOpenness * maximumOpennessRatio;
}

std::optional<FaceRegion> BlinkFinder::sameFace(const FaceRegion& face, const FaceAnalysis& other)
{
    // The photos of a group are near-identical: the same person is where the face was.
    std::optional<FaceRegion> nearest;
    double nearestDistance = face.box.width() * maximumMatchDistancePerFaceWidth;
    for (const FaceRegion& candidate : other.faces) {
        const double distance = QLineF(face.box.center(), candidate.box.center()).length();
        if (distance <= nearestDistance) {
            nearest = candidate;
            nearestDistance = distance;
        }
    }
    return nearest;
}
