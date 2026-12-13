#include "GroupListPanel.h"

#include "culling/CullingSession.h"
#include "models/GroupListModel.h"
#include "widgets/GroupItemDelegate.h"
#include "widgets/SegmentedControl.h"

#include <QListView>
#include <QVBoxLayout>

GroupListPanel::GroupListPanel(ThumbnailCache& thumbnails, const CullingSession& session,
                               const QList<QAction*>& filterActions, QWidget* parent)
    : QWidget(parent)
    , m_session(session)
{
    m_groups = new GroupListModel(thumbnails, session, this);
    m_filter = new GroupFilterModel(*m_groups, session, this);
    m_filterControl = createFilterControl(filterActions);
    m_list = createList();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 0);
    layout->setSpacing(4);
    layout->addWidget(m_filterControl);
    layout->addWidget(m_list);

    connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this, &GroupListPanel::showCurrentGroup);
}

void GroupListPanel::setPhotos(const QList<PhotoRecord>* photos)
{
    m_groups->setPhotos(photos);
}

void GroupListPanel::appendGroups(const QList<PhotoGroup>& groups)
{
    m_groups->appendGroups(groups);
}

void GroupListPanel::clearGroups()
{
    m_groups->clearGroups();
}

const QList<PhotoGroup>& GroupListPanel::groups() const
{
    return m_groups->groups();
}

GroupFilterModel::Filter GroupListPanel::filter() const
{
    return m_filter->filter();
}

int GroupListPanel::rowCount() const
{
    return m_filter->rowCount();
}

int GroupListPanel::currentRow() const
{
    return m_list->currentIndex().row();
}

int GroupListPanel::currentGroupNumber() const
{
    return m_filter->sourceRow(currentRow()) + 1;
}

PhotoGroup GroupListPanel::groupAtRow(int row) const
{
    return m_groups->group(m_filter->sourceRow(row));
}

void GroupListPanel::selectGroup(int row)
{
    if (row >= 0 && row < m_filter->rowCount())
        m_list->setCurrentIndex(m_filter->index(row, 0));
}

void GroupListPanel::moveSelection(int offset)
{
    selectGroup(currentRow() + offset);
}

void GroupListPanel::selectNextGroupToDo()
{
    selectGroup(nextGroupToDoRow());
}

void GroupListPanel::advanceToNextGroup()
{
    const int row = nextGroupToDoRow();
    if (row >= 0) {
        selectGroup(row);
    } else if (m_filter->filter() == GroupFilterModel::Filter::ToDo) {
        // The last group to do is finished: the list empties and shows that every group is done.
        m_filter->refresh(-1);
        emit rowsRefreshed();
    } else {
        selectGroup(currentRow() + 1);
    }
}

bool GroupListPanel::selectGroupOfPhoto(qsizetype photoIndex)
{
    const int row = m_filter->rowForSourceRow(m_groups->rowOfPhoto(photoIndex));
    if (row < 0)
        return false;
    selectGroup(row);
    return true;
}

void GroupListPanel::pinGroupOfPhoto(qsizetype photoIndex)
{
    m_filter->refresh(m_groups->rowOfPhoto(photoIndex));
}

void GroupListPanel::setFilter(GroupFilterModel::Filter filter)
{
    const int sourceRow = m_filter->sourceRow(currentRow());
    m_filter->setFilter(filter);
    selectClosestGroup(sourceRow);
    emit rowsRefreshed();
}

void GroupListPanel::setGroupCounts(qsizetype doneGroups, qsizetype totalGroups)
{
    m_filterControl->setSegmentText(static_cast<int>(GroupFilterModel::Filter::ToDo), tr("To do  %1").arg(totalGroups - doneGroups));
    m_filterControl->setSegmentText(static_cast<int>(GroupFilterModel::Filter::Done), tr("Done  %1").arg(doneGroups));
    m_filterControl->setSegmentText(static_cast<int>(GroupFilterModel::Filter::All), tr("All  %1").arg(totalGroups));
}

SegmentedControl* GroupListPanel::createFilterControl(const QList<QAction*>& filterActions)
{
    // Segments and actions follow the order of GroupFilterModel::Filter.
    auto* control = new SegmentedControl;
    for (QAction* action : filterActions)
        control->addSegment(action);
    filterActions[static_cast<int>(m_filter->filter())]->setChecked(true);
    return control;
}

QListView* GroupListPanel::createList()
{
    auto* list = new QListView;
    list->setModel(m_filter);
    list->setItemDelegate(new GroupItemDelegate(list));
    list->setFocusPolicy(Qt::NoFocus);
    list->setMouseTracking(true);
    list->viewport()->setAttribute(Qt::WA_Hover);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    return list;
}

void GroupListPanel::showCurrentGroup(const QModelIndex& current)
{
    m_list->scrollTo(current);
    emit currentGroupChanged(current.isValid() ? current.row() : -1);
    // Deferred, since rows must not be removed while the selection model notifies the change.
    QMetaObject::invokeMethod(this, &GroupListPanel::refreshFilter, Qt::QueuedConnection);
}

void GroupListPanel::refreshFilter()
{
    const QModelIndex current = m_list->currentIndex();
    m_filter->refresh(current.isValid() ? m_filter->sourceRow(current.row()) : -1);
    if (m_list->currentIndex().isValid())
        m_list->scrollTo(m_list->currentIndex());
    emit rowsRefreshed();
}

int GroupListPanel::nextGroupToDoRow() const
{
    const int rowCount = m_filter->rowCount();
    for (int step = 1; step <= rowCount; ++step) {
        const int row = (currentRow() + step) % rowCount;
        if (!m_session.isDone(groupAtRow(row)))
            return row;
    }
    return -1;
}

void GroupListPanel::selectClosestGroup(int sourceRow)
{
    const int rowCount = m_filter->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        if (m_filter->sourceRow(row) >= sourceRow) {
            selectGroup(row);
            return;
        }
    }
    selectGroup(rowCount - 1);
}
