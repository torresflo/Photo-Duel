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
}

GroupFilterModel::Filter GroupFilterModel::filter() const
{
    return m_filter;
}

void GroupFilterModel::setFilter(Filter filter)
{
    beginFilterChange();
    m_filter = filter;
    endFilterChange(Direction::Rows);
}

void GroupFilterModel::refresh()
{
    setFilter(m_filter);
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
    if (m_filter == Filter::All)
        return true;
    const bool done = m_session.isDone(m_groups.group(sourceRow));
    return m_filter == Filter::Done ? done : !done;
}
