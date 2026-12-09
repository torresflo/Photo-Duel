#pragma once

#include "PhotoGrouper.h"
#include "PhotoRecord.h"

#include <QAbstractListModel>

class ThumbnailCache;

class GroupPhotosModel : public QAbstractListModel
{
    Q_OBJECT

public:
    static constexpr QSize thumbnailSize{400, 400};
    static constexpr QSize itemSize{410, 440};

    explicit GroupPhotosModel(ThumbnailCache& thumbnails, QObject* parent = nullptr);

    void setPhotos(const QList<PhotoRecord>* photos);
    void setGroup(const PhotoGroup& group);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

private:
    ThumbnailCache& m_thumbnails;
    const QList<PhotoRecord>* m_photos = nullptr;
    QList<qsizetype> m_photoIndexes;

    QString describe(int row) const;
    void refreshPhoto(qsizetype photoIndex);
};
