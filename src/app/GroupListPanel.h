#pragma once

#include "analysis/PhotoRecord.h"
#include "grouping/PhotoGrouper.h"
#include "models/GroupFilterModel.h"

#include <QWidget>

class CullingSession;
class GroupListModel;
class QAction;
class QListView;
class SegmentedControl;
class ThumbnailCache;

class GroupListPanel : public QWidget
{
    Q_OBJECT

public:
    GroupListPanel(ThumbnailCache& thumbnails, const CullingSession& session, const QList<QAction*>& filterActions,
                   QWidget* parent = nullptr);

    void setPhotos(const QList<PhotoRecord>* photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void clearGroups();
    const QList<PhotoGroup>& groups() const;
    GroupFilterModel::Filter filter() const;

    int rowCount() const;
    int currentRow() const;
    int currentGroupNumber() const;
    PhotoGroup groupAtRow(int row) const;

    void selectGroup(int row);
    void moveSelection(int offset);
    void selectNextGroupToDo();
    void advanceToNextGroup();
    bool selectGroupOfPhoto(qsizetype photoIndex);
    void pinGroupOfPhoto(qsizetype photoIndex);
    void setFilter(GroupFilterModel::Filter filter);
    void setGroupCounts(qsizetype doneGroups, qsizetype totalGroups);

signals:
    void currentGroupChanged(int row);
    void rowsRefreshed();

private:
    const CullingSession& m_session;
    GroupListModel* m_groups = nullptr;
    GroupFilterModel* m_filter = nullptr;
    SegmentedControl* m_filterControl = nullptr;
    QListView* m_list = nullptr;

    SegmentedControl* createFilterControl(const QList<QAction*>& filterActions);
    QListView* createList();
    void showCurrentGroup(const QModelIndex& current);
    void refreshFilter();
    int nextGroupToDoRow() const;
    void selectClosestGroup(int sourceRow);
};
