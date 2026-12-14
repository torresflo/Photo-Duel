#pragma once

#include <QCoreApplication>
#include <QKeySequence>
#include <QList>

class ComparisonView;
class CullingSession;
class EmptyStateView;
class GroupListPanel;
class HeaderBar;
class PhotoImageCache;
struct PhotoRecord;
class QAction;
class QActionGroup;
class QLabel;
class QMainWindow;
class QMenu;
class QSplitter;
class QStackedWidget;
class QUndoStack;
class QWidget;
class SegmentedControl;
class ShortcutHintBar;
class ThumbnailCache;
class Toast;

class MainWindowUi
{
    Q_DECLARE_TR_FUNCTIONS(MainWindowUi)

public:
    MainWindowUi(QMainWindow& window, QUndoStack& undoStack, const QList<PhotoRecord>& photos, PhotoImageCache& images,
                 ThumbnailCache& thumbnails, const CullingSession& session);

    QAction* openAction = nullptr;
    QAction* reopenAction = nullptr;
    QAction* showInFileManagerAction = nullptr;
    QAction* applyAction = nullptr;
    QAction* quitAction = nullptr;
    QAction* undoAction = nullptr;
    QAction* redoAction = nullptr;
    QAction* keepAction = nullptr;
    QAction* rejectAction = nullptr;
    QAction* cycleDecisionAction = nullptr;
    QAction* rightWinsAction = nullptr;
    QList<QAction*> keepOnlyActions;
    QAction* keepSuggestedAction = nullptr;
    QAction* keepUndecidedAction = nullptr;
    QAction* rejectUndecidedAction = nullptr;
    QAction* resetGroupAction = nullptr;
    QAction* nextGroupAction = nullptr;
    QAction* previousGroupAction = nullptr;
    QAction* nextGroupToDoAction = nullptr;
    QAction* firstGroupAction = nullptr;
    QAction* lastGroupAction = nullptr;
    QAction* nextPhotoAction = nullptr;
    QAction* previousPhotoAction = nullptr;
    QList<QAction*> viewModeActions;
    QAction* lockPhotoAction = nullptr;
    QAction* actualSizeAction = nullptr;
    QAction* faceZoomAction = nullptr;
    QAction* fitOrExitFullScreenAction = nullptr;
    QAction* showToDoAction = nullptr;
    QAction* showDoneAction = nullptr;
    QAction* showAllAction = nullptr;
    QAction* overlaysAction = nullptr;
    QAction* hintBarAction = nullptr;
    QAction* fullScreenAction = nullptr;
    QAction* groupingSettingsAction = nullptr;
    QAction* faceSettingsAction = nullptr;
    QActionGroup* themeActions = nullptr;
    QAction* keyboardShortcutsAction = nullptr;
    QAction* aboutAction = nullptr;
    QAction* aboutQtAction = nullptr;

    QList<QAction*> folderActions;
    QList<QAction*> groupListActions;
    QList<QAction*> groupActions;
    QList<QAction*> duelActions;

    QStackedWidget* pages = nullptr;
    EmptyStateView* welcome = nullptr;
    QWidget* workspace = nullptr;
    HeaderBar* header = nullptr;
    QSplitter* splitter = nullptr;
    GroupListPanel* groupListPanel = nullptr;
    QStackedWidget* viewStack = nullptr;
    ComparisonView* comparisonView = nullptr;
    EmptyStateView* emptyState = nullptr;
    Toast* toast = nullptr;
    ShortcutHintBar* hintBar = nullptr;
    QLabel* photoLabel = nullptr;

private:
    static constexpr int numberedPhotoCount = 9;

    QMainWindow& m_window;

    void createMenus(QUndoStack& undoStack);
    void createFileMenu();
    void createEditMenu(QUndoStack& undoStack);
    void createDecideMenu();
    void createNavigateMenu();
    void createViewMenu();
    void createViewModeActions(QMenu& viewMenu);
    void createFilterActions(QMenu& viewMenu);
    void createThemeMenu(QMenu& viewMenu);
    void createHelpMenu();
    void addMenuActionsToWindow(const QMenu& menu);
    QAction* addShortcutAction(QMenu& menu, const QString& text, const QList<QKeySequence>& shortcuts);
    QAction* addCheckableAction(QMenu& menu, const QString& text, bool checked);
    void makeExclusive(const QList<QAction*>& actions);

    void createCentralWidget(const QList<PhotoRecord>& photos, PhotoImageCache& images, ThumbnailCache& thumbnails,
                             const CullingSession& session);
    QWidget* createWorkspace(const QList<PhotoRecord>& photos, PhotoImageCache& images, ThumbnailCache& thumbnails,
                             const CullingSession& session);
    QWidget* createViewArea(const QList<PhotoRecord>& photos, PhotoImageCache& images, const CullingSession& session);
    SegmentedControl* createViewModeControl();
    ShortcutHintBar* createHintBar();
    void createStatusBar();
};
