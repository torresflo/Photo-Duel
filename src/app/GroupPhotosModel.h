#pragma once

#include "FolderAnalyzer.h"

#include <QAbstractListModel>

class ThumbnailCache;

class GroupPhotosModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit GroupPhotosModel(ThumbnailCache& thumbnails, QObject* parent = nullptr);

    static constexpr QSize thumbnailSize{400, 400};
    static constexpr QSize itemSize{410, 440};

    void setAnalysis(const FolderAnalysis* analysis);
    void setGroup(int groupRow);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;

private:
    ThumbnailCache& m_thumbnails;
    const FolderAnalysis* m_analysis = nullptr;
    QList<qsizetype> m_photoIndexes;

    QString describe(int row) const;
    void refreshPhoto(qsizetype photoIndex);
};
