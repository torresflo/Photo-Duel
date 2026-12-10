#include "culling/BestPhotoPicker.h"

std::optional<qsizetype> BestPhotoPicker::bestPhoto(const QList<PhotoRecord>& photos,
                                                    const QList<qsizetype>& photoIndexes)
{
    // A suggestion is only made once every photo of the group has been scored.
    std::optional<qsizetype> best;
    for (const qsizetype photoIndex : photoIndexes) {
        const std::optional<double>& sharpness = photos[photoIndex].sharpness;
        if (!sharpness)
            return std::nullopt;
        if (!best || *sharpness > *photos[*best].sharpness)
            best = photoIndex;
    }
    return best;
}

std::optional<double> BestPhotoPicker::relativeSharpness(const QList<PhotoRecord>& photos,
                                                         const QList<qsizetype>& photoIndexes, qsizetype photoIndex)
{
    const std::optional<qsizetype> best = bestPhoto(photos, photoIndexes);
    if (!best || *photos[*best].sharpness <= 0.0)
        return std::nullopt;
    return *photos[photoIndex].sharpness / *photos[*best].sharpness;
}
