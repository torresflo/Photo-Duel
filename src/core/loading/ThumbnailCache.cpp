#include "loading/ThumbnailCache.h"

ThumbnailCache::ThumbnailCache(const QSize& boundingSize, PhotoImageLoader::Source source, qint64 maximumBytes,
                               QObject* parent)
    : QObject(parent)
    , m_boundingSize(boundingSize)
    , m_source(source)
    , m_images(maximumBytes)
{
}

ThumbnailCache::~ThumbnailCache()
{
    m_threadPool.clear();
    m_threadPool.waitForDone();
}

void ThumbnailCache::setPhotos(const QList<PhotoRecord>& photos)
{
    cancelPendingRequests();
    m_photos = photos;
    m_images.clear();
    ++m_generation;
}

QImage ThumbnailCache::thumbnail(qsizetype photoIndex)
{
    if (const QImage* image = m_images.object(photoIndex))
        return *image;
    request(photoIndex);
    return {};
}

void ThumbnailCache::cancelPendingRequests()
{
    m_threadPool.clear();
    m_pendingIndexes.clear();
}

void ThumbnailCache::request(qsizetype photoIndex)
{
    if (photoIndex < 0 || photoIndex >= m_photos.size() || m_pendingIndexes.contains(photoIndex))
        return;
    m_pendingIndexes.insert(photoIndex);

    m_threadPool.start([this, photo = m_photos[photoIndex], photoIndex, generation = m_generation,
                        boundingSize = m_boundingSize, source = m_source] {
        const QImage image = PhotoImageLoader().load(photo, boundingSize, source);
        QMetaObject::invokeMethod(this, [this, generation, photoIndex, image] { store(generation, photoIndex, image); },
                                  Qt::QueuedConnection);
    });
}

void ThumbnailCache::store(quint64 generation, qsizetype photoIndex, const QImage& image)
{
    if (generation != m_generation)
        return;
    m_pendingIndexes.remove(photoIndex);
    const qint64 cost = std::max<qint64>(1, image.sizeInBytes());
    m_images.insert(photoIndex, new QImage(image), cost);
    emit thumbnailReady(photoIndex);
}
