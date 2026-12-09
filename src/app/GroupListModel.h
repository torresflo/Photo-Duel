#pragma once

#include "PhotoGrouper.h"
#include "PhotoRecord.h"

#include <QAbstractListModel>
#include <QHash>
#include <QPixmap>

class ThumbnailCache;

class GroupListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    static constexpr QSize coverSize{96, 72};

    explicit GroupListModel(ThumbnailCache& thumbnails, QObject* parent = nullptr);

    void setPhotos(const QList<PhotoRecord>* photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    PhotoGroup group(int row) const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

private:
    ThumbnailCache& m_thumbnails;
    const QList<PhotoRecord>* m_photos = nullptr;
    QList<PhotoGroup> m_groups;
    QHash<qsizetype, int> m_rowByCoverPhoto;

    QString describe(const PhotoGroup& group, int row) const;
    QPixmap coverPixmap(const QImage& thumbnail) const;
    void refreshCover(qsizetype photoIndex);
};
