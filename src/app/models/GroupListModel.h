#pragma once

#include "grouping/PhotoGrouper.h"
#include "analysis/PhotoRecord.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QHash>

class CullingSession;
class ThumbnailCache;

class GroupListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role
    {
        CoverRole = Qt::UserRole + 1,
        GroupNumberRole,
        PhotoCountRole,
        KeptCountRole,
        RejectedCountRole,
        IsDoneRole,
        StartTimeRole,
        SpanSecondsRole,
    };

    GroupListModel(ThumbnailCache& thumbnails, const CullingSession& session, QObject* parent = nullptr);

    void setPhotos(const QList<PhotoRecord>* photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void clearGroups();
    PhotoGroup group(int row) const;
    const QList<PhotoGroup>& groups() const;
    int rowOfPhoto(qsizetype photoIndex) const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

private:
    ThumbnailCache& m_thumbnails;
    const CullingSession& m_session;
    const QList<PhotoRecord>* m_photos = nullptr;
    QList<PhotoGroup> m_groups;
    QHash<qsizetype, int> m_rowByPhoto;

    QDateTime startTime(const PhotoGroup& group) const;
    double spanSeconds(const PhotoGroup& group) const;
    QString describe(const PhotoGroup& group, int row) const;
    void refreshCover(qsizetype photoIndex);
    void refreshDecisions(const QList<qsizetype>& photoIndexes);
};
