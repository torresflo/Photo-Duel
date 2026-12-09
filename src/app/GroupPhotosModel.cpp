#include "GroupPhotosModel.h"

#include "ThumbnailCache.h"

#include <QFileInfo>
#include <QPixmap>

GroupPhotosModel::GroupPhotosModel(ThumbnailCache& thumbnails, QObject* parent)
    : QAbstractListModel(parent)
    , m_thumbnails(thumbnails)
{
    connect(&m_thumbnails, &ThumbnailCache::thumbnailReady, this, &GroupPhotosModel::refreshPhoto);
}

void GroupPhotosModel::setAnalysis(const FolderAnalysis* analysis)
{
    beginResetModel();
    m_analysis = analysis;
    m_photoIndexes.clear();
    endResetModel();
}

void GroupPhotosModel::setGroup(int groupRow)
{
    beginResetModel();
    m_thumbnails.cancelPendingRequests();
    const bool isValidRow = m_analysis && groupRow >= 0 && groupRow < m_analysis->groups.size();
    m_photoIndexes = isValidRow ? m_analysis->groups[groupRow].photoIndexes : QList<qsizetype>();
    endResetModel();
}

int GroupPhotosModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_photoIndexes.size());
}

QVariant GroupPhotosModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_photoIndexes.size())
        return {};
    if (role == Qt::DisplayRole)
        return describe(index.row());
    if (role == Qt::DecorationRole) {
        const QImage image = m_thumbnails.thumbnail(m_photoIndexes[index.row()]);
        return image.isNull() ? QVariant() : QVariant(QPixmap::fromImage(image));
    }
    if (role == Qt::SizeHintRole)
        return itemSize;
    if (role == Qt::ToolTipRole)
        return m_analysis->photos[m_photoIndexes[index.row()]].file.path;
    return {};
}

QString GroupPhotosModel::describe(int row) const
{
    const PhotoRecord& photo = m_analysis->photos[m_photoIndexes[row]];
    const PhotoRecord& first = m_analysis->photos[m_photoIndexes.first()];
    const double offsetSeconds = (photo.timestampMilliseconds() - first.timestampMilliseconds()) / 1000.0;
    return tr("%1. %2  +%3 s")
        .arg(row + 1)
        .arg(QFileInfo(photo.file.path).fileName())
        .arg(offsetSeconds, 0, 'f', 2);
}

void GroupPhotosModel::refreshPhoto(qsizetype photoIndex)
{
    const qsizetype row = m_photoIndexes.indexOf(photoIndex);
    if (row < 0)
        return;
    const QModelIndex changed = index(static_cast<int>(row));
    emit dataChanged(changed, changed, {Qt::DecorationRole});
}
