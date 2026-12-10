#pragma once

#include "analysis/PhotoRecord.h"
#include "loading/PhotoImageLoader.h"

#include <QCache>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QThreadPool>

class ThumbnailCache : public QObject
{
    Q_OBJECT

public:
    ThumbnailCache(const QSize& boundingSize, PhotoImageLoader::Source source, qint64 maximumBytes,
                   QObject* parent = nullptr);
    ~ThumbnailCache() override;

    void setPhotos(const QList<PhotoRecord>& photos);
    QImage thumbnail(qsizetype photoIndex);
    void cancelPendingRequests();

signals:
    void thumbnailReady(qsizetype photoIndex);

private:
    QSize m_boundingSize;
    PhotoImageLoader::Source m_source;
    QList<PhotoRecord> m_photos;
    QCache<qsizetype, QImage> m_images;
    QSet<qsizetype> m_pendingIndexes;
    quint64 m_generation = 0;
    QThreadPool m_threadPool;

    void request(qsizetype photoIndex);
    void store(quint64 generation, qsizetype photoIndex, const QImage& image);
};
