#include "models/GroupListModel.h"

#include "culling/CullingSession.h"
#include "loading/ThumbnailCache.h"

#include <QColor>
#include <QSet>
#include <QPixmap>

GroupListModel::GroupListModel(ThumbnailCache& thumbnails, const CullingSession& session, QObject* parent)
    : QAbstractListModel(parent)
    , m_thumbnails(thumbnails)
    , m_session(session)
{
    connect(&m_thumbnails, &ThumbnailCache::thumbnailReady, this, &GroupListModel::refreshCover);
    connect(&m_session, &CullingSession::decisionsChanged, this, &GroupListModel::refreshDecisions);
}

void GroupListModel::setPhotos(const QList<PhotoRecord>* photos)
{
    beginResetModel();
    m_photos = photos;
    m_groups.clear();
    m_rowByPhoto.clear();
    endResetModel();
}

void GroupListModel::appendGroups(const QList<PhotoGroup>& groups)
{
    if (groups.isEmpty())
        return;
    const int firstRow = static_cast<int>(m_groups.size());
    beginInsertRows({}, firstRow, firstRow + static_cast<int>(groups.size()) - 1);
    for (const PhotoGroup& group : groups) {
        for (const qsizetype photoIndex : group.photoIndexes)
            m_rowByPhoto.insert(photoIndex, static_cast<int>(m_groups.size()));
        m_groups.append(group);
    }
    endInsertRows();
}

void GroupListModel::clearGroups()
{
    beginResetModel();
    m_groups.clear();
    m_rowByPhoto.clear();
    endResetModel();
}

PhotoGroup GroupListModel::group(int row) const
{
    return row >= 0 && row < m_groups.size() ? m_groups[row] : PhotoGroup{};
}

const QList<PhotoGroup>& GroupListModel::groups() const
{
    return m_groups;
}

int GroupListModel::rowOfPhoto(qsizetype photoIndex) const
{
    return m_rowByPhoto.value(photoIndex, -1);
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
    if (role == Qt::ForegroundRole && m_session.isDone(group))
        return QColor(Qt::gray);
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
    return tr("#%1 · %2 photos%3\n%4 · %5 s")
        .arg(row + 1)
        .arg(group.photoIndexes.size())
        .arg(describeDecisions(group), start.toString("yyyy-MM-dd HH:mm:ss"))
        .arg(spanSeconds, 0, 'f', 1);
}

QString GroupListModel::describeDecisions(const PhotoGroup& group) const
{
    const qsizetype kept = m_session.count(group, Decision::Keep);
    const qsizetype rejected = m_session.count(group, Decision::Reject);
    if (kept == 0 && rejected == 0)
        return {};
    return QString(" · ✔%1 ✖%2").arg(kept).arg(rejected);
}

void GroupListModel::refreshCover(qsizetype photoIndex)
{
    const int row = rowOfPhoto(photoIndex);
    if (row < 0)
        return;
    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed, {Qt::DecorationRole});
}

void GroupListModel::refreshDecisions(const QList<qsizetype>& photoIndexes)
{
    QSet<int> rows;
    for (const qsizetype photoIndex : photoIndexes)
        rows.insert(rowOfPhoto(photoIndex));
    rows.remove(-1);
    for (const int row : std::as_const(rows)) {
        const QModelIndex changed = index(row);
        emit dataChanged(changed, changed, {Qt::DisplayRole, Qt::ForegroundRole});
    }
}
