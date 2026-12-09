#include "GroupListModel.h"

#include "ThumbnailCache.h"

#include <QPixmap>

GroupListModel::GroupListModel(ThumbnailCache& thumbnails, QObject* parent)
    : QAbstractListModel(parent)
    , m_thumbnails(thumbnails)
{
    connect(&m_thumbnails, &ThumbnailCache::thumbnailReady, this, &GroupListModel::refreshCover);
}

void GroupListModel::setPhotos(const QList<PhotoRecord>* photos)
{
    beginResetModel();
    m_photos = photos;
    m_groups.clear();
    m_rowByCoverPhoto.clear();
    endResetModel();
}

void GroupListModel::appendGroups(const QList<PhotoGroup>& groups)
{
    if (groups.isEmpty())
        return;
    const int firstRow = static_cast<int>(m_groups.size());
    beginInsertRows({}, firstRow, firstRow + static_cast<int>(groups.size()) - 1);
    for (const PhotoGroup& group : groups) {
        m_rowByCoverPhoto.insert(group.photoIndexes.first(), static_cast<int>(m_groups.size()));
        m_groups.append(group);
    }
    endInsertRows();
}

PhotoGroup GroupListModel::group(int row) const
{
    return row >= 0 && row < m_groups.size() ? m_groups[row] : PhotoGroup{};
}

int GroupListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_groups.size());
}

QVariant GroupListModel::data(const QModelIndex& index, int role) const
{
    if (!m_photos || !index.isValid() || index.row() >= m_groups.size())
        return {};
    const PhotoGroup& group = m_groups[index.row()];
    if (role == Qt::DisplayRole)
        return describe(group, index.row());
    if (role == Qt::DecorationRole)
        return coverPixmap(m_thumbnails.thumbnail(group.photoIndexes.first()));
    return {};
}

QPixmap GroupListModel::coverPixmap(const QImage& thumbnail) const
{
    if (thumbnail.isNull()) {
        QPixmap placeholder(coverSize);
        placeholder.fill(Qt::lightGray);
        return placeholder;
    }
    const QImage filled = thumbnail.scaled(coverSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QRect centered(QPoint((filled.width() - coverSize.width()) / 2, (filled.height() - coverSize.height()) / 2),
                         coverSize);
    return QPixmap::fromImage(filled.copy(centered));
}

QString GroupListModel::describe(const PhotoGroup& group, int row) const
{
    const PhotoRecord& first = (*m_photos)[group.photoIndexes.first()];
    const PhotoRecord& last = (*m_photos)[group.photoIndexes.last()];
    const QDateTime start = first.metadata.captureTime.value_or(first.file.lastModified);
    const double spanSeconds = (last.timestampMilliseconds() - first.timestampMilliseconds()) / 1000.0;
    return tr("#%1 · %2 photos\n%3 · %4 s")
        .arg(row + 1)
        .arg(group.photoIndexes.size())
        .arg(start.toString("yyyy-MM-dd HH:mm:ss"))
        .arg(spanSeconds, 0, 'f', 1);
}

void GroupListModel::refreshCover(qsizetype photoIndex)
{
    const auto row = m_rowByCoverPhoto.constFind(photoIndex);
    if (row == m_rowByCoverPhoto.cend())
        return;
    const QModelIndex changed = index(*row);
    emit dataChanged(changed, changed, {Qt::DecorationRole});
}
