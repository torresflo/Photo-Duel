#include "MainWindowUi.h"

#include "filemanager/FileManager.h"
#include "theme/Theme.h"
#include "views/ComparisonView.h"
#include "views/GroupListPanel.h"
#include "widgets/EmptyStateView.h"
#include "widgets/HeaderBar.h"
#include "widgets/SegmentedControl.h"
#include "widgets/ShortcutHintBar.h"
#include "widgets/Toast.h"

#include <QActionGroup>
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QUndoStack>
#include <QVBoxLayout>

MainWindowUi::MainWindowUi(QMainWindow& window, QUndoStack& undoStack, const QList<PhotoRecord>& photos,
                           PhotoImageCache& images, ThumbnailCache& thumbnails, const CullingSession& session)
    : m_window(window)
{
    createMenus(undoStack);
    createCentralWidget(photos, images, thumbnails, session);
    createStatusBar();
}

void MainWindowUi::createMenus(QUndoStack& undoStack)
{
    createFileMenu();
    createEditMenu(undoStack);
    createDecideMenu();
    createNavigateMenu();
    createViewMenu();
    createHelpMenu();
    for (QAction* menuAction : m_window.menuBar()->actions())
        addMenuActionsToWindow(*menuAction->menu());
}

void MainWindowUi::createFileMenu()
{
    QMenu* fileMenu = m_window.menuBar()->addMenu(tr("&File"));
    openAction = addShortcutAction(*fileMenu, tr("&Open Folder…"), {QKeySequence::Open});
    showInFileManagerAction = addShortcutAction(*fileMenu, tr("&Show in %1").arg(FileManager::name()), {Qt::CTRL | Qt::Key_R});
    applyAction = addShortcutAction(*fileMenu, tr("&Apply Decisions…"), {Qt::CTRL | Qt::Key_Return, Qt::CTRL | Qt::Key_Enter});
    fileMenu->addSeparator();
    quitAction = addShortcutAction(*fileMenu, tr("&Quit"), {Qt::CTRL | Qt::Key_Q});
    groupActions.append(showInFileManagerAction);

    reopenAction = new QAction(&m_window);
}

void MainWindowUi::createEditMenu(QUndoStack& undoStack)
{
    QMenu* editMenu = m_window.menuBar()->addMenu(tr("&Edit"));
    undoAction = undoStack.createUndoAction(&m_window, tr("&Undo"));
    undoAction->setShortcuts(QKeySequence::Undo);
    redoAction = undoStack.createRedoAction(&m_window, tr("&Redo"));
    redoAction->setShortcuts(QKeySequence::Redo);
    editMenu->addAction(undoAction);
    editMenu->addAction(redoAction);
}

void MainWindowUi::createDecideMenu()
{
    QMenu* decideMenu = m_window.menuBar()->addMenu(tr("&Decide"));
    keepAction = addShortcutAction(*decideMenu, tr("Keep"), {Qt::Key_K});
    rejectAction = addShortcutAction(*decideMenu, tr("Reject"), {Qt::Key_X});
    cycleDecisionAction = addShortcutAction(*decideMenu, tr("Cycle Undecided / Keep / Reject"), {Qt::Key_Space});
    rightWinsAction = addShortcutAction(*decideMenu, tr("Right Wins: Reject Left, Lock Right"), {Qt::Key_W});
    decideMenu->addSeparator();
    QMenu* keepOnlyMenu = decideMenu->addMenu(tr("Keep Only Photo N, Reject Others, Next Group"));
    for (int position = 0; position < numberedPhotoCount; ++position) {
        const auto key = static_cast<Qt::Key>(Qt::Key_1 + position);
        keepOnlyActions.append(
            addShortcutAction(*keepOnlyMenu, tr("Photo %1").arg(position + 1), {key, Qt::KeypadModifier | key}));
    }
    keepSuggestedAction = addShortcutAction(*decideMenu, tr("Keep Suggested ★, Reject Others, Next Group"),
                                            {Qt::Key_Return, Qt::Key_Enter});
    keepUndecidedAction = addShortcutAction(*decideMenu, tr("Keep Undecided, Next Group"), {Qt::SHIFT | Qt::Key_K});
    rejectUndecidedAction = addShortcutAction(*decideMenu, tr("Reject Undecided, Next Group"), {Qt::SHIFT | Qt::Key_X});
    resetGroupAction = addShortcutAction(*decideMenu, tr("Reset Group to Undecided"), {Qt::Key_Backspace});
    groupActions << keepAction << rejectAction << cycleDecisionAction << keepOnlyMenu->menuAction() << keepSuggestedAction
                 << keepUndecidedAction << rejectUndecidedAction << resetGroupAction;
    duelActions.append(rightWinsAction);
}

void MainWindowUi::createNavigateMenu()
{
    QMenu* navigateMenu = m_window.menuBar()->addMenu(tr("&Navigate"));
    nextGroupAction = addShortcutAction(*navigateMenu, tr("Next Group"), {Qt::Key_Down, Qt::Key_PageDown});
    previousGroupAction = addShortcutAction(*navigateMenu, tr("Previous Group"), {Qt::Key_Up, Qt::Key_PageUp});
    nextGroupToDoAction = addShortcutAction(*navigateMenu, tr("Next Group To Do"), {Qt::Key_N});
    firstGroupAction = addShortcutAction(*navigateMenu, tr("First Group"), {Qt::Key_Home});
    lastGroupAction = addShortcutAction(*navigateMenu, tr("Last Group"), {Qt::Key_End});
    navigateMenu->addSeparator();
    nextPhotoAction = addShortcutAction(*navigateMenu, tr("Next Photo"), {Qt::Key_Right});
    previousPhotoAction = addShortcutAction(*navigateMenu, tr("Previous Photo"), {Qt::Key_Left});
    groupListActions << nextGroupToDoAction << firstGroupAction << lastGroupAction;
    groupActions << nextPhotoAction << previousPhotoAction;
}

void MainWindowUi::createViewMenu()
{
    QMenu* viewMenu = m_window.menuBar()->addMenu(tr("&View"));
    createViewModeActions(*viewMenu);
    viewMenu->addSeparator();
    lockPhotoAction = addShortcutAction(*viewMenu, tr("Lock Photo on the Left"), {Qt::Key_Tab});
    actualSizeAction = addShortcutAction(*viewMenu, tr("Actual Size / Fit"), {Qt::Key_Z});
    faceZoomAction = addShortcutAction(*viewMenu, tr("Zoom to Next Face"), {Qt::Key_E});
    fitOrExitFullScreenAction = addShortcutAction(*viewMenu, tr("Fit / Exit Full Screen"), {Qt::Key_Escape});
    viewMenu->addSeparator();
    createFilterActions(*viewMenu);
    viewMenu->addSeparator();
    overlaysAction = addCheckableAction(*viewMenu, tr("Show Photo Overlays"), true);
    overlaysAction->setShortcut(Qt::Key_H);
    hintBarAction = addCheckableAction(*viewMenu, tr("Show Shortcut Hints"), true);
    fullScreenAction = addCheckableAction(*viewMenu, tr("Full Screen"), false);
    fullScreenAction->setShortcut(Qt::Key_F11);
    viewMenu->addSeparator();
    groupingSettingsAction = addShortcutAction(*viewMenu, tr("Grouping Settings…"), {Qt::Key_S});
    faceSettingsAction = addShortcutAction(*viewMenu, tr("Face Settings…"), {Qt::SHIFT | Qt::Key_E});
    createThemeMenu(*viewMenu);
    duelActions.append(lockPhotoAction);
    groupActions << actualSizeAction << faceZoomAction << overlaysAction;
}

void MainWindowUi::createViewModeActions(QMenu& viewMenu)
{
    // In the order of ViewMode.
    QAction* duelAction = addShortcutAction(viewMenu, tr("Duel"), {Qt::Key_D});
    QAction* singleAction = addShortcutAction(viewMenu, tr("Single Photo"), {Qt::Key_F});
    QAction* gridAction = addShortcutAction(viewMenu, tr("Grid"), {Qt::Key_G});
    viewModeActions = {duelAction, singleAction, gridAction};
    makeExclusive(viewModeActions);
    duelActions.append(duelAction);
    groupActions << singleAction << gridAction;
}

void MainWindowUi::createFilterActions(QMenu& viewMenu)
{
    showToDoAction = addShortcutAction(viewMenu, tr("Show Groups To Do"), {Qt::CTRL | Qt::Key_1});
    showDoneAction = addShortcutAction(viewMenu, tr("Show Done Groups"), {Qt::CTRL | Qt::Key_2});
    showAllAction = addShortcutAction(viewMenu, tr("Show All Groups"), {Qt::CTRL | Qt::Key_3});
    const QList<QAction*> filterActions{showToDoAction, showDoneAction, showAllAction};
    makeExclusive(filterActions);
    folderActions.append(filterActions);
}

void MainWindowUi::createThemeMenu(QMenu& viewMenu)
{
    QMenu* themeMenu = viewMenu.addMenu(tr("&Theme"));
    themeActions = new QActionGroup(&m_window);
    const QList<std::pair<Theme::Mode, QString>> modes{
        {Theme::Mode::System, tr("&System")},
        {Theme::Mode::Light, tr("&Light")},
        {Theme::Mode::Dark, tr("&Dark")},
    };
    for (const auto& [mode, text] : modes) {
        QAction* action = addCheckableAction(*themeMenu, text, false);
        action->setData(static_cast<int>(mode));
        themeActions->addAction(action);
    }
}

void MainWindowUi::createHelpMenu()
{
    QMenu* helpMenu = m_window.menuBar()->addMenu(tr("&Help"));
    keyboardShortcutsAction = addShortcutAction(*helpMenu, tr("Keyboard Shortcuts…"), {Qt::Key_Question, Qt::Key_F1});
    helpMenu->addSeparator();
    aboutAction = helpMenu->addAction(tr("About Photo Duel…"));
    aboutQtAction = helpMenu->addAction(tr("About Qt…"));
}

void MainWindowUi::addMenuActionsToWindow(const QMenu& menu)
{
    // The shortcuts of a hidden menu bar stop firing: the window holds the actions too, for full screen.
    for (QAction* action : menu.actions()) {
        if (action->menu())
            addMenuActionsToWindow(*action->menu());
        else
            m_window.addAction(action);
    }
}

QAction* MainWindowUi::addShortcutAction(QMenu& menu, const QString& text, const QList<QKeySequence>& shortcuts)
{
    QAction* action = menu.addAction(text);
    action->setShortcuts(shortcuts);
    return action;
}

QAction* MainWindowUi::addCheckableAction(QMenu& menu, const QString& text, bool checked)
{
    QAction* action = menu.addAction(text);
    action->setCheckable(true);
    action->setChecked(checked);
    return action;
}

void MainWindowUi::makeExclusive(const QList<QAction*>& actions)
{
    auto* group = new QActionGroup(&m_window);
    for (QAction* action : actions) {
        action->setCheckable(true);
        group->addAction(action);
    }
}

void MainWindowUi::createCentralWidget(const QList<PhotoRecord>& photos, PhotoImageCache& images,
                                       ThumbnailCache& thumbnails, const CullingSession& session)
{
    welcome = new EmptyStateView;
    workspace = createWorkspace(photos, images, thumbnails, session);
    pages = new QStackedWidget;
    pages->addWidget(welcome);
    pages->addWidget(workspace);
    m_window.setCentralWidget(pages);
    comparisonView->setFocus();
}

QWidget* MainWindowUi::createWorkspace(const QList<PhotoRecord>& photos, PhotoImageCache& images,
                                       ThumbnailCache& thumbnails, const CullingSession& session)
{
    SegmentedControl* viewModeControl = createViewModeControl();
    header = new HeaderBar(*applyAction, *viewModeControl);
    // In the order of GroupFilterModel::Filter.
    groupListPanel = new GroupListPanel(photos, thumbnails, session, {showToDoAction, showDoneAction, showAllAction});
    splitter = new QSplitter;
    splitter->addWidget(groupListPanel);
    splitter->addWidget(createViewArea(photos, images, session));
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({300, 1100});

    auto* container = new QWidget;
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(header);
    layout->addWidget(splitter, 1);
    return container;
}

QWidget* MainWindowUi::createViewArea(const QList<PhotoRecord>& photos, PhotoImageCache& images,
                                      const CullingSession& session)
{
    comparisonView = new ComparisonView(photos, images, session);
    emptyState = new EmptyStateView;
    viewStack = new QStackedWidget;
    viewStack->addWidget(comparisonView);
    viewStack->addWidget(emptyState);
    toast = new Toast(viewStack);
    QObject::connect(viewStack, &QStackedWidget::currentChanged, toast, &QWidget::raise);
    hintBar = createHintBar();

    auto* area = new QWidget;
    auto* layout = new QVBoxLayout(area);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(viewStack, 1);
    layout->addWidget(hintBar);
    return area;
}

SegmentedControl* MainWindowUi::createViewModeControl()
{
    // Segments follow the order of ViewMode.
    auto* control = new SegmentedControl;
    const QStringList texts{tr("Duel"), tr("Single"), tr("Grid")};
    for (int index = 0; index < viewModeActions.size(); ++index) {
        control->addSegment(viewModeActions[index]);
        control->setSegmentText(index, texts[index]);
    }
    return control;
}

ShortcutHintBar* MainWindowUi::createHintBar()
{
    // Ordered by importance: the bar drops the last ones when it is too narrow.
    const QList<ShortcutHintBar::Hint> hints{
        {{"1–9"}, tr("keep one, reject others")},
        {{"Enter"}, tr("keep ★")},
        {{"K"}, tr("keep")},
        {{"X"}, tr("reject")},
        {{"Ctrl+Z"}, tr("undo")},
        {{"↑", "↓"}, tr("group")},
        {{"←", "→"}, tr("photo")},
        {{QKeySequence(ComparisonView::blinkKey).toString(QKeySequence::NativeText)}, tr("hold to blink")},
        {{"D", "F", "G"}, tr("duel / single / grid")},
        {{"Z"}, tr("zoom")},
        {{"E"}, tr("zoom to face")},
        {{"H"}, tr("hide overlays")},
        {{"F11"}, tr("full screen")},
    };
    return new ShortcutHintBar(hints, {{"?"}, tr("all shortcuts")});
}

void MainWindowUi::createStatusBar()
{
    photoLabel = new QLabel;
    m_window.statusBar()->addWidget(photoLabel, 1);
}
