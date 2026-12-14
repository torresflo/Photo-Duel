#pragma once

#include "imaging/ColorHistogram.h"
#include "analysis/FolderScanner.h"
#include "faces/FaceAnalysis.h"
#include "metadata/PhotoMetadata.h"

#include <QFileInfo>

#include <optional>

struct PhotoRecord
{
    PhotoFile file;
    PhotoMetadata metadata;
    std::optional<quint64> perceptualHash;
    std::optional<ColorHistogram> colorHistogram;
    std::optional<double> sharpness;
    std::optional<FaceAnalysis> faces;

    QString fileName() const
    {
        return QFileInfo(file.path).fileName();
    }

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
