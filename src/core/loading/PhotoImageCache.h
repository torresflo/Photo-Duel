#pragma once

#include "analysis/PhotoRecord.h"

#include <QCache>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QThreadPool>

enum class ImageLevel { Thumbnail, Screen, Full };

enum class RequestPriority { Prefetch = 0, Visible = 10 };

class PhotoImageCache : public QObject
{
    Q_OBJECT

public:
    static constexpr int thumbnailLongSide = 512;
    static constexpr int screenLongSide = 2048;

    explicit PhotoImageCache(qint64 maximumBytes, QObject* parent = nullptr);
    ~PhotoImageCache() override;

    void setPhotos(const QList<PhotoRecord>& photos);
    QImage image(qsizetype photoIndex, ImageLevel level) const;
    QImage bestAvailableImage(qsizetype photoIndex, ImageLevel preferredLevel) const;
    void request(qsizetype photoIndex, ImageLevel level, RequestPriority priority);
    void cancelPendingRequests();

    static ImageLevel levelForLongSide(double longSidePixels);

signals:
    void imageReady(qsizetype photoIndex, ImageLevel level);

private:
    QList<PhotoRecord> m_photos;
    QCache<quint64, QImage> m_images;
    QSet<quint64> m_pendingKeys;
    quint64 m_generation = 0;
    QThreadPool m_threadPool;

    static quint64 cacheKey(qsizetype photoIndex, ImageLevel level);
    static QImage load(const PhotoRecord& photo, ImageLevel level);
    void store(quint64 generation, qsizetype photoIndex, ImageLevel level, const QImage& image);
};
