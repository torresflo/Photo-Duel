#include "models/GroupFilterModel.h"

#include "culling/CullingSession.h"
#include "models/GroupListModel.h"

GroupFilterModel::GroupFilterModel(GroupListModel& groups, const CullingSession& session, QObject* parent)
    : QSortFilterProxyModel(parent)
    , m_groups(groups)
    , m_session(session)
{
    // Groups stay listed when decided, so the list does not jump while culling: filters apply on refresh().
    setDynamicSortFilter(false);
    setSourceModel(&groups);
    connect(&groups, &QAbstractItemModel::modelAboutToBeReset, this, [this] { m_pinnedSourceRow = -1; });
}

GroupFilterModel::Filter GroupFilterModel::filter() const
{
    return m_filter;
}

void GroupFilterModel::setFilter(Filter filter)
{
    applyFilter(filter, -1);
}

void GroupFilterModel::refresh(int pinnedSourceRow)
{
    applyFilter(m_filter, pinnedSourceRow);
}

void GroupFilterModel::applyFilter(Filter filter, int pinnedSourceRow)
{
    beginFilterChange();
    m_filter = filter;
    m_pinnedSourceRow = pinnedSourceRow;
    endFilterChange(Direction::Rows);
}

int GroupFilterModel::sourceRow(int row) const
{
    return mapToSource(index(row, 0)).row();
}

int GroupFilterModel::rowForSourceRow(int sourceRow) const
{
    return mapFromSource(m_groups.index(sourceRow)).row();
}

bool GroupFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex&) const
{
    // The pinned group is the one being looked at: it stays listed until another one is selected.
    if (m_filter == Filter::All || sourceRow == m_pinnedSourceRow)
        return true;
    const bool done = m_session.isDone(m_groups.group(sourceRow));
    return m_filter == Filter::Done ? done : !done;
}
