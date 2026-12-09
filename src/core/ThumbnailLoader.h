#pragma once

#include "PhotoRecord.h"

#include <QImage>

class ThumbnailLoader
{
public:
    enum class Source { PreferEmbedded, DecodeFile };

    QImage load(const PhotoRecord& photo, const QSize& boundingSize, Source source) const;
    QImage loadEmbedded(const PhotoRecord& photo) const;
    QImage decodeScaled(const QString& filePath, const QSize& boundingSize) const;
    QImage applyOrientation(const QImage& image, int orientation) const;
};
