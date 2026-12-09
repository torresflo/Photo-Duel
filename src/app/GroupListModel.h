#pragma once

#include "FolderAnalyzer.h"

#include <QAbstractListModel>
#include <QHash>
#include <QPixmap>

class ThumbnailCache;

class GroupListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit GroupListModel(ThumbnailCache& thumbnails, QObject* parent = nullptr);

    static constexpr QSize coverSize{96, 72};

    void setAnalysis(const FolderAnalysis* analysis);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

private:
    ThumbnailCache& m_thumbnails;
    const FolderAnalysis* m_analysis = nullptr;
    QHash<qsizetype, int> m_rowByCoverPhoto;

    QString describe(const PhotoGroup& group, int row) const;
    QPixmap coverPixmap(const QImage& thumbnail) const;
    void refreshCover(qsizetype photoIndex);
};
