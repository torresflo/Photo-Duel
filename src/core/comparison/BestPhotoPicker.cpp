#include "comparison/BestPhotoPicker.h"

#include <algorithm>

std::optional<qsizetype> BestPhotoPicker::bestPhoto(const QList<PhotoRecord>& photos,
                                                    const QList<qsizetype>& photoIndexes)
{
    // A suggestion is only made once every photo of the group has been scored.
    const bool facesCompared = comparesFaces(photos, photoIndexes);
    std::optional<qsizetype> best;
    for (const qsizetype photoIndex : photoIndexes) {
        const std::optional<double> score = sharpness(photos[photoIndex], facesCompared);
        if (!score)
            return std::nullopt;
        if (!best || *score > *sharpness(photos[*best], facesCompared))
            best = photoIndex;
    }
    return best;
}

bool BestPhotoPicker::comparesFaces(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes)
{
    // Faces decide only when every photo shows one; otherwise the whole frame is compared.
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
