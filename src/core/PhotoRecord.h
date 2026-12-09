#pragma once

#include "FolderScanner.h"
#include "PhotoMetadata.h"

#include <optional>

struct PhotoRecord
{
    PhotoFile file;
    PhotoMetadata metadata;
    std::optional<quint64> perceptualHash;
    std::optional<double> sharpness;

    qint64 timestampMilliseconds() const
    {
        return metadata.captureTime ? metadata.captureTime->toMSecsSinceEpoch()
                                    : file.lastModified.toMSecsSinceEpoch();
    }

    QSize orientedPixelSize() const
    {
        const bool isQuarterTurned = metadata.orientation >= 5;
        return isQuarterTurned ? metadata.pixelSize.transposed() : metadata.pixelSize;
    }
};
