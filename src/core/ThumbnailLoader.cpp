#include "ThumbnailLoader.h"

#include <QFile>
#include <QImageReader>
#include <QTransform>

QImage ThumbnailLoader::load(const PhotoRecord& photo, const QSize& boundingSize, Source source) const
{
    if (source == Source::PreferEmbedded) {
        const QImage embedded = loadEmbedded(photo);
        if (!embedded.isNull())
            return embedded.scaled(boundingSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return decodeScaled(photo.file.path, boundingSize);
}

QImage ThumbnailLoader::loadEmbedded(const PhotoRecord& photo) const
{
    const auto& range = photo.metadata.embeddedThumbnail;
    if (!range)
        return {};
    QFile file(photo.file.path);
    if (!file.open(QIODevice::ReadOnly) || !file.seek(range->offset))
        return {};
    const QImage image = QImage::fromData(file.read(range->length), "JPG");
    return applyOrientation(image, photo.metadata.orientation);
}

QImage ThumbnailLoader::decodeScaled(const QString& filePath, const QSize& boundingSize) const
{
    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    const bool isRotated = reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
    const QSize storedBounds = isRotated ? boundingSize.transposed() : boundingSize;
    const QSize storedSize = reader.size();
    if (storedSize.isValid() && (storedSize.width() > storedBounds.width() || storedSize.height() > storedBounds.height()))
        reader.setScaledSize(storedSize.scaled(storedBounds, Qt::KeepAspectRatio));
    return reader.read();
}

QImage ThumbnailLoader::applyOrientation(const QImage& image, int orientation) const
{
    switch (orientation) {
    case 2: return image.flipped(Qt::Horizontal);
    case 3: return image.flipped(Qt::Horizontal | Qt::Vertical);
    case 4: return image.flipped(Qt::Vertical);
    case 5: return image.flipped(Qt::Horizontal).transformed(QTransform().rotate(270));
    case 6: return image.transformed(QTransform().rotate(90));
    case 7: return image.flipped(Qt::Horizontal).transformed(QTransform().rotate(90));
    case 8: return image.transformed(QTransform().rotate(270));
    default: return image;
    }
}
