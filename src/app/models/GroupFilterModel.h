#pragma once

#include <QSortFilterProxyModel>

class CullingSession;
class GroupListModel;

class GroupFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    enum class Filter
    {
        ToDo,
        Done,
        All,
    };

    GroupFilterModel(GroupListModel& groups, const CullingSession& session, QObject* parent = nullptr);

    Filter filter() const;
    void setFilter(Filter filter);
    void refresh(int pinnedSourceRow);
    int sourceRow(int row) const;
    int rowForSourceRow(int sourceRow) const;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    const GroupListModel& m_groups;
    const CullingSession& m_session;
    Filter m_filter = Filter::ToDo;
    int m_pinnedSourceRow = -1;

    void applyFilter(Filter filter, int pinnedSourceRow);
};
