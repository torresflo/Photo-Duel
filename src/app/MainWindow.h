#pragma once

#include "culling/Decision.h"
#include "analysis/FolderAnalyzer.h"
#include "GroupView.h"
#include "models/GroupFilterModel.h"
#include "grouping/GroupingParameters.h"
#include "trash/TrashOperation.h"
#include "trash/TrashPlan.h"
#include "theme/Theme.h"

#include <QFutureWatcher>
#include <QHash>
#include <QMainWindow>

#include <atomic>

class CullingSession;
class EmptyStateView;
class GroupListModel;
class HeaderBar;
class PhotoImageCache;
class QActionGroup;
class QLabel;
class QListView;
class SegmentedControl;
class ShortcutHintBar;
class Toast;
class QSplitter;
class QStackedWidget;
class QUndoStack;
class ThumbnailCache;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void openFolder(const QString& folderPath);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    static constexpr qint64 imageCacheBytes = 2048LL * 1024 * 1024;
    static constexpr int numberedPhotoCount = 9;

    Theme* m_theme = nullptr;
    ThumbnailCache* m_coverThumbnails = nullptr;
    PhotoImageCache* m_images = nullptr;
    CullingSession* m_session = nullptr;
    QUndoStack* m_undoStack = nullptr;
    GroupListModel* m_groupListModel = nullptr;
    GroupFilterModel* m_groupFilter = nullptr;
    QAction* m_openAction = nullptr;
    QAction* m_reopenAction = nullptr;
    QAction* m_applyAction = nullptr;
    QAction* m_groupingSettingsAction = nullptr;
    QAction* m_showToDoAction = nullptr;
    QAction* m_showDoneAction = nullptr;
    QAction* m_showAllAction = nullptr;
    QAction* m_overlaysAction = nullptr;
    QAction* m_hintBarAction = nullptr;
    QAction* m_fullScreenAction = nullptr;
    QAction* m_nextGroupAction = nullptr;
    QAction* m_previousGroupAction = nullptr;
    QList<QAction*> m_viewModeActions;
    QList<QAction*> m_keepOnlyActions;
    QList<QAction*> m_folderActions;
    QList<QAction*> m_groupListActions;
    QList<QAction*> m_groupActions;
    QList<QAction*> m_duelActions;
    QActionGroup* m_themeActions = nullptr;
    QStackedWidget* m_pages = nullptr;
    EmptyStateView* m_welcome = nullptr;
    QWidget* m_workspace = nullptr;
    HeaderBar* m_header = nullptr;
    SegmentedControl* m_filterControl = nullptr;
    SegmentedControl* m_viewModeControl = nullptr;
    QSplitter* m_splitter = nullptr;
    QWidget* m_groupPanel = nullptr;
    QListView* m_groupList = nullptr;
    QStackedWidget* m_viewStack = nullptr;
    GroupView* m_groupView = nullptr;
    EmptyStateView* m_emptyState = nullptr;
    Toast* m_toast = nullptr;
    ShortcutHintBar* m_hintBar = nullptr;
    QLabel* m_photoLabel = nullptr;
    QFutureWatcher<FolderAnalysis> m_analysisWatcher;
    std::atomic_bool m_stopRequested = false;
    FolderAnalysis m_analysis;
    qint64 m_analysisStartMilliseconds = 0;
    GroupingParameters m_parameters;
    std::optional<qsizetype> m_pendingFocusPhoto;

    void createViews();
    QWidget* createWorkspace();
    QWidget* createGroupPanel();
    SegmentedControl* createFilterControl();
    QListView* createGroupList();
    QWidget* createViewArea();
    SegmentedControl* createViewModeControl();
    ShortcutHintBar* createHintBar();
    void setHintBarVisible(bool visible);
    void setFullScreen(bool fullScreen);
    void fitOrExitFullScreen();
    void createStatusBar();
    void createMenus();
    void createFileMenu();
    void createEditMenu();
    void createDecideMenu();
    void createNavigateMenu();
    void createViewMenu();
    void createViewModeActions(QMenu* viewMenu);
    void createFilterActions(QMenu* viewMenu);
    void createThemeMenu(QMenu* viewMenu);
    void createHelpMenu();
    void addMenuActionsToWindow(const QMenu& menu);
    QAction* addShortcutAction(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                               const std::function<void()>& handler);
    void makeExclusive(const QList<QAction*>& actions);
    void updateActionAvailability();
    static void setActionsEnabled(const QList<QAction*>& actions, bool enabled);

    void restoreSettings();
    void setThemeMode(Theme::Mode mode);
    void showWelcome();
    void reopenLastFolder();
    void saveGroupingParameters() const;
    void chooseFolder();
    void showCurrentPhotoInExplorer();
    void showGroupingSettings();
    void showKeyboardShortcuts();
    void showAbout();
    void startAnalysis(const std::function<FolderAnalysis(const AnalysisCallbacks&)>& analysis);
    void stopAnalysis();
    void regroup(const GroupingParameters& parameters);
    void revealPendingFocus();
    bool revealPhoto(qsizetype photoIndex);
    void selectGroupNearPhoto(qsizetype photoIndex);
    AnalysisCallbacks createAnalysisCallbacks();
    void showPhotos(const QList<PhotoRecord>& photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void applySharpness(const QHash<qsizetype, double>& sharpnessByPhoto);
    void showProgress(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos);
    void finishAnalysis();

    PhotoGroup groupAtRow(int row) const;
    int currentGroupNumber() const;
    int currentRow() const;
    void selectGroup(int row);
    void moveGroupSelection(int offset);
    void selectNextGroupToDo();
    void advanceToNextGroup();
    int nextGroupToDoRow() const;
    void showGroup(const QModelIndex& current);
    void refreshGroupFilter();
    void prefetchNeighborGroups(int row);
    void setGroupFilter(GroupFilterModel::Filter filter);
    void selectClosestGroup(int sourceRow);
    void showViewMode(GroupView::ViewMode mode);

    void decideCurrentPhoto(Decision decision);
    void cycleCurrentDecision();
    void keepOnlyPhoto(qsizetype position);
    void keepSuggestedPhoto();
    void decideUndecidedPhotos(Decision decision);
    void rightWins();
    void applyDecisions(const QHash<qsizetype, Decision>& decisions, const QString& text);
    void revealCommand(int commandIndex);

    void moveRejectedPhotosToTrash();
    bool confirmTrash(const TrashPlan& plan);
    TrashReport runTrash(const TrashPlan& plan);
    void reportTrash(const TrashReport& report);
    QString fileName(qsizetype photoIndex) const;
    static QString countText(qsizetype count, const QString& singular, const QString& plural);

    void showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count);
    void updateDecisionSummary();
    void updateEmptyState();
    void showEmptyState();
    void showAllGroupsDoneState();
    QString describeExposure(const PhotoMetadata& metadata) const;
};
