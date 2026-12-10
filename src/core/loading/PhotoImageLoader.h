#pragma once

#include "analysis/PhotoRecord.h"

#include <QImage>

class PhotoImageLoader
{
public:
    enum class Source { PreferEmbedded, DecodeFile };

    QImage load(const PhotoRecord& photo, const QSize& boundingSize, Source source) const;
    QImage loadEmbedded(const PhotoRecord& photo) const;
    QImage decodeScaled(const QString& filePath, const QSize& boundingSize) const;
    QImage decodeFull(const QString& filePath) const;
    QImage applyOrientation(const QImage& image, int orientation) const;

private:
    QImage toDisplayFormat(const QImage& image) const;
};
