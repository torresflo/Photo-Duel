#include "loading/PhotoImageCache.h"

#include "loading/PhotoImageLoader.h"

PhotoImageCache::PhotoImageCache(qint64 maximumBytes, QObject* parent)
    : QObject(parent)
    , m_images(maximumBytes)
{
}

PhotoImageCache::~PhotoImageCache()
{
    m_threadPool.clear();
    m_threadPool.waitForDone();
}

void PhotoImageCache::setPhotos(const QList<PhotoRecord>& photos)
{
    cancelPendingRequests();
    m_photos = photos;
    m_images.clear();
    ++m_generation;
}

QImage PhotoImageCache::image(qsizetype photoIndex, ImageLevel level) const
{
    const QImage* cached = m_images.object(cacheKey(photoIndex, level));
    return cached ? *cached : QImage();
}

QImage PhotoImageCache::bestAvailableImage(qsizetype photoIndex, ImageLevel preferredLevel) const
{
    const QList<ImageLevel> levels{ImageLevel::Full, ImageLevel::Screen, ImageLevel::Thumbnail};
    for (const ImageLevel level : levels) {
        if (level > preferredLevel)
            continue;
        if (const QImage found = image(photoIndex, level); !found.isNull())
            return found;
    }
    for (auto level = levels.crbegin(); level != levels.crend(); ++level) {
        if (const QImage found = image(photoIndex, *level); !found.isNull())
            return found;
    }
    return {};
}

void PhotoImageCache::request(qsizetype photoIndex, ImageLevel level, RequestPriority priority)
{
    const quint64 key = cacheKey(photoIndex, level);
    if (photoIndex < 0 || photoIndex >= m_photos.size() || m_pendingKeys.contains(key) || m_images.contains(key))
        return;
    m_pendingKeys.insert(key);

    m_threadPool.start(
        [this, photo = m_photos[photoIndex], photoIndex, level, generation = m_generation] {
            const QImage loaded = load(photo, level);
            QMetaObject::invokeMethod(
                this, [this, generation, photoIndex, level, loaded] { store(generation, photoIndex, level, loaded); },
                Qt::QueuedConnection);
        },
        static_cast<int>(priority));
}

void PhotoImageCache::cancelPendingRequests()
{
    m_threadPool.clear();
    m_pendingKeys.clear();
}

ImageLevel PhotoImageCache::levelForLongSide(double longSidePixels)
{
    if (longSidePixels <= thumbnailLongSide)
        return ImageLevel::Thumbnail;
    if (longSidePixels <= screenLongSide)
        return ImageLevel::Screen;
    return ImageLevel::Full;
}

quint64 PhotoImageCache::cacheKey(qsizetype photoIndex, ImageLevel level)
{
    return static_cast<quint64>(photoIndex) * 4 + static_cast<quint64>(level);
}

QImage PhotoImageCache::load(const PhotoRecord& photo, ImageLevel level)
{
    const PhotoImageLoader loader;
    switch (level) {
    case ImageLevel::Thumbnail:
        return loader.load(photo, QSize(thumbnailLongSide, thumbnailLongSide), PhotoImageLoader::Source::PreferEmbedded);
    case ImageLevel::Screen:
        return loader.decodeScaled(photo.file.path, QSize(screenLongSide, screenLongSide));
    case ImageLevel::Full:
        return loader.decodeFull(photo.file.path);
    }
    return {};
}

void PhotoImageCache::store(quint64 generation, qsizetype photoIndex, ImageLevel level, const QImage& image)
{
    if (generation != m_generation)
        return;
    const quint64 key = cacheKey(photoIndex, level);
    m_pendingKeys.remove(key);
    if (image.isNull())
        return;
    m_images.insert(key, new QImage(image), std::max<qint64>(1, image.sizeInBytes()));
    emit imageReady(photoIndex, level);
}
