#include "comparison/BestPhotoPicker.h"

#include "comparison/BlinkFinder.h"

#include <algorithm>

std::optional<qsizetype> BestPhotoPicker::bestPhoto(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                                    const FaceParameters& parameters)
{
    // A suggestion is only made once every photo of the group has been scored, and never on closed eyes
    // unless every photo has them.
    const bool facesCompared = comparesFaces(photos, photoIndexes, parameters);
    const bool isScored = std::all_of(photoIndexes.cbegin(), photoIndexes.cend(), [&](qsizetype photoIndex) {
        return sharpness(photos[photoIndex], facesCompared).has_value();
    });
    if (!isScored)
        return std::nullopt;
    const QSet<qsizetype> closedEyes = BlinkFinder::photosWithClosedEyes(photos, photoIndexes, parameters);
    const bool everyPhotoHasClosedEyes = closedEyes.size() == photoIndexes.size();
    std::optional<qsizetype> best;
    for (const qsizetype photoIndex : photoIndexes) {
        if (closedEyes.contains(photoIndex) && !everyPhotoHasClosedEyes)
            continue;
        if (!best || *sharpness(photos[photoIndex], facesCompared) > *sharpness(photos[*best], facesCompared))
            best = photoIndex;
    }
    return best;
}

bool BestPhotoPicker::comparesFaces(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                    const FaceParameters& parameters)
{
    // Faces decide only when every photo shows one; otherwise the whole frame is compared.
    if (!parameters.analyzesFaces || !parameters.judgesSharpnessOnFaces)
        return false;
    return !photoIndexes.isEmpty() && std::all_of(photoIndexes.cbegin(), photoIndexes.cend(), [&photos](qsizetype index) {
        const PhotoRecord& photo = photos[index];
        return photo.sharpness && photo.faces && photo.faces->sharpness();
    });
}

std::optional<double> BestPhotoPicker::relativeSharpness(const PhotoRecord& photo, const PhotoRecord& best,
                                                         bool comparesFaces)
{
    const std::optional<double> score = sharpness(photo, comparesFaces);
    const std::optional<double> bestScore = sharpness(best, comparesFaces);
    if (!score || !bestScore || *bestScore <= 0.0)
        return std::nullopt;
    return *score / *bestScore;
}

std::optional<double> BestPhotoPicker::sharpness(const PhotoRecord& photo, bool comparesFaces)
{
    if (!comparesFaces || !photo.sharpness)
        return photo.sharpness;
    return photo.faces ? photo.faces->sharpness() : std::nullopt;
}
