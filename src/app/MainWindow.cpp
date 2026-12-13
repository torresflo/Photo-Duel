#include "MainWindow.h"

#include "culling/BestPhotoPicker.h"
#include "culling/CullingSession.h"
#include "culling/DecisionCommand.h"
#include "culling/DecisionStore.h"
#include "models/GroupListModel.h"
#include "GroupView.h"
#include "dialogs/GroupingDialog.h"
#include "grouping/GroupingSettings.h"
#include "loading/PhotoImageCache.h"
#include "trash/RecycleBin.h"
#include "dialogs/ShortcutDialog.h"
#include "loading/ThumbnailCache.h"
#include "widgets/EmptyStateView.h"
#include "widgets/GroupItemDelegate.h"
#include "widgets/HeaderBar.h"
#include "widgets/SegmentedControl.h"
#include "widgets/ShortcutHintBar.h"
#include "widgets/Toast.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QListView>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QtConcurrent>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Photo Duel");
    resize(1400, 900);

    m_theme = new Theme(this);
    m_coverThumbnails = new ThumbnailCache(QSize(128, 128), PhotoImageLoader::Source::PreferEmbedded, 64 * 1024 * 1024, this);
    m_images = new PhotoImageCache(imageCacheBytes, this);
    m_session = new CullingSession(this);
    m_undoStack = new QUndoStack(this);
    m_groupListModel = new GroupListModel(*m_coverThumbnails, *m_session, this);
    m_groupFilter = new GroupFilterModel(*m_groupListModel, *m_session, this);

    createMenus();
    createViews();
    createStatusBar();
    restoreSettings();
    showWelcome();
    connect(&m_analysisWatcher, &QFutureWatcher<FolderAnalysis>::finished, this, &MainWindow::finishAnalysis);
    connect(m_session, &CullingSession::decisionsChanged, this, &MainWindow::updateDecisionSummary);
    connect(m_session, &CullingSession::saveFailed, this, [this] {
        const QString path = FolderDatabase::filePath(m_analysis.folderPath, DecisionStore::fileName);
        m_toast->showMessage(tr("Could not save decisions in %1").arg(QDir::toNativeSeparators(path)), 5000);
    });
}

MainWindow::~MainWindow()
{
    m_stopRequested = true;
    m_analysisWatcher.waitForFinished();
}

void MainWindow::openFolder(const QString& folderPath)
{
    stopAnalysis();
    QSettings().setValue("lastFolder", folderPath);
    setWindowTitle(QString("Photo Duel - %1").arg(QFileInfo(folderPath).fileName()));
    m_header->setFolder(folderPath);
    m_header->setStatus(tr("Reading photos…"));
    m_pages->setCurrentWidget(m_workspace);
    m_analysis.folderPath = folderPath;
    m_pendingFocusPhoto.reset();
    const GroupingParameters parameters = m_parameters;
    startAnalysis([folderPath, parameters](const AnalysisCallbacks& callbacks) {
        return FolderAnalyzer(parameters).analyze(folderPath, callbacks);
    });
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    QSettings settings;
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("window/splitter", m_splitter->saveState());
    event->accept();
}

void MainWindow::restoreSettings()
{
    QSettings settings;
    restoreGeometry(settings.value("window/geometry").toByteArray());
    m_splitter->restoreState(settings.value("window/splitter").toByteArray());
    // The saved state includes a handle width, so the thin handle is set after restoring it.
    m_splitter->setHandleWidth(1);
    m_parameters = GroupingSettings(settings).load();
    m_hintBarAction->setChecked(settings.value("view/shortcutHints", true).toBool());
    m_fullScreenAction->setChecked(isFullScreen());
    setThemeMode(Theme::modeFromName(settings.value("appearance/theme").toString()));
}

void MainWindow::setThemeMode(Theme::Mode mode)
{
    m_theme->setMode(mode);
    QSettings().setValue("appearance/theme", Theme::modeName(mode));
    for (QAction* action : m_themeActions->actions())
        action->setChecked(action->data().toInt() == static_cast<int>(mode));
}

void MainWindow::showWelcome()
{
    QList<QAction*> actions{m_openAction};
    const QFileInfo lastFolder(QSettings().value("lastFolder").toString());
    if (lastFolder.isDir()) {
        m_reopenAction->setText(tr("Reopen %1").arg(lastFolder.fileName().replace('&', "&&")));
        actions.append(m_reopenAction);
    }
    m_welcome->setContent(tr("Photo Duel"),
                          tr("Open a folder: its similar photos are grouped, then you keep the best of each group "
                             "from the keyboard. Press ? to see every shortcut."),
                          actions);
    m_pages->setCurrentWidget(m_welcome);
    updateActionAvailability();
}

void MainWindow::reopenLastFolder()
{
    openFolder(QSettings().value("lastFolder").toString());
}

void MainWindow::saveGroupingParameters() const
{
    QSettings settings;
    GroupingSettings(settings).save(m_parameters);
}

void MainWindow::createViews()
{
    m_welcome = new EmptyStateView;
    m_workspace = createWorkspace();
    m_pages = new QStackedWidget;
    m_pages->addWidget(m_welcome);
    m_pages->addWidget(m_workspace);
    setCentralWidget(m_pages);
    m_groupView->setFocus();

    connect(m_groupList->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::showGroup);
    connect(m_groupView, &GroupView::currentPhotoChanged, this, &MainWindow::showPhotoInformation);
    connect(m_groupView, &GroupView::viewModeChanged, this, &MainWindow::showViewMode);
    showViewMode(m_groupView->viewMode());
}

QWidget* MainWindow::createWorkspace()
{
    m_viewModeControl = createViewModeControl();
    m_header = new HeaderBar(*m_applyAction, *m_viewModeControl);
    m_splitter = new QSplitter;
    m_groupPanel = createGroupPanel();
    m_splitter->addWidget(m_groupPanel);
    m_splitter->addWidget(createViewArea());
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({300, 1100});

    auto* workspace = new QWidget;
    auto* layout = new QVBoxLayout(workspace);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_splitter, 1);
    return workspace;
}

QWidget* MainWindow::createViewArea()
{
    m_groupView = new GroupView(*m_images, *m_session);
    m_emptyState = new EmptyStateView;
    m_viewStack = new QStackedWidget;
    m_viewStack->addWidget(m_groupView);
    m_viewStack->addWidget(m_emptyState);
    m_toast = new Toast(m_viewStack);
    connect(m_viewStack, &QStackedWidget::currentChanged, m_toast, &QWidget::raise);
    m_hintBar = createHintBar();

    auto* area = new QWidget;
    auto* layout = new QVBoxLayout(area);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_viewStack, 1);
    layout->addWidget(m_hintBar);
    return area;
}

SegmentedControl* MainWindow::createViewModeControl()
{
    // Segments follow the order of GroupView::ViewMode.
    auto* control = new SegmentedControl;
    const QStringList texts{tr("Duel"), tr("Single"), tr("Grid")};
    for (int index = 0; index < m_viewModeActions.size(); ++index) {
        control->addSegment(m_viewModeActions[index]);
        control->setSegmentText(index, texts[index]);
    }
    return control;
}

ShortcutHintBar* MainWindow::createHintBar()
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
        {{"D", "F", "G"}, tr("duel / single / grid")},
        {{"Z"}, tr("zoom")},
        {{"H"}, tr("hide overlays")},
        {{"F11"}, tr("full screen")},
    };
    return new ShortcutHintBar(hints, {{"?"}, tr("all shortcuts")});
}

void MainWindow::setHintBarVisible(bool visible)
{
    m_hintBar->setVisible(visible);
    QSettings().setValue("view/shortcutHints", visible);
}

void MainWindow::setFullScreen(bool fullScreen)
{
    setWindowState(windowState().setFlag(Qt::WindowFullScreen, fullScreen));
    menuBar()->setVisible(!fullScreen);
    statusBar()->setVisible(!fullScreen);
    m_groupPanel->setVisible(!fullScreen);
}

void MainWindow::fitOrExitFullScreen()
{
    if (isFullScreen() && !m_groupView->isZoomed())
        m_fullScreenAction->setChecked(false);
    else
        m_groupView->resetZoom();
}

QWidget* MainWindow::createGroupPanel()
{
    m_filterControl = createFilterControl();
    m_groupList = createGroupList();

    auto* panel = new QWidget;
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(8, 8, 8, 0);
    layout->setSpacing(4);
    layout->addWidget(m_filterControl);
    layout->addWidget(m_groupList);
    return panel;
}

SegmentedControl* MainWindow::createFilterControl()
{
    // Segments follow the order of GroupFilterModel::Filter.
    auto* control = new SegmentedControl;
    for (QAction* action : {m_showToDoAction, m_showDoneAction, m_showAllAction})
        control->addSegment(action);
    return control;
}

QListView* MainWindow::createGroupList()
{
    auto* list = new QListView;
    list->setModel(m_groupFilter);
    list->setItemDelegate(new GroupItemDelegate(list));
    list->setFocusPolicy(Qt::NoFocus);
    list->setMouseTracking(true);
    list->viewport()->setAttribute(Qt::WA_Hover);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    return list;
}

void MainWindow::createStatusBar()
{
    m_photoLabel = new QLabel;
    statusBar()->addWidget(m_photoLabel, 1);
}

void MainWindow::createMenus()
{
    createFileMenu();
    createEditMenu();
    createDecideMenu();
    createNavigateMenu();
    createViewMenu();
    createHelpMenu();
    for (QAction* menuAction : menuBar()->actions())
        addMenuActionsToWindow(*menuAction->menu());
}

void MainWindow::createFileMenu()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    m_openAction = fileMenu->addAction(tr("&Open Folder…"), QKeySequence::Open, this, &MainWindow::chooseFolder);
    m_groupActions.append(addShortcutAction(fileMenu, tr("&Show in Explorer"), {Qt::CTRL | Qt::Key_R},
                                            [this] { showCurrentPhotoInExplorer(); }));
    m_applyAction = addShortcutAction(fileMenu, tr("&Apply Decisions…"), {Qt::CTRL | Qt::Key_Return, Qt::CTRL | Qt::Key_Enter},
                                      [this] { moveRejectedPhotosToTrash(); });
    fileMenu->addSeparator();
    fileMenu->addAction(tr("&Quit"), QKeySequence(Qt::CTRL | Qt::Key_Q), this, &QWidget::close);

    m_reopenAction = new QAction(this);
    connect(m_reopenAction, &QAction::triggered, this, &MainWindow::reopenLastFolder);
}

void MainWindow::createEditMenu()
{
    QMenu* editMenu = menuBar()->addMenu(tr("&Edit"));
    // The stack's own connection runs first, so the command index already points past the change.
    QAction* undoAction = m_undoStack->createUndoAction(this, tr("&Undo"));
    undoAction->setShortcuts(QKeySequence::Undo);
    connect(undoAction, &QAction::triggered, this, [this] {
        revealCommand(m_undoStack->index());
        m_toast->showMessage(tr("Undone: %1").arg(m_undoStack->text(m_undoStack->index())));
    });
    QAction* redoAction = m_undoStack->createRedoAction(this, tr("&Redo"));
    redoAction->setShortcuts(QKeySequence::Redo);
    connect(redoAction, &QAction::triggered, this, [this] {
        revealCommand(m_undoStack->index() - 1);
        m_toast->showMessage(tr("Redone: %1").arg(m_undoStack->text(m_undoStack->index() - 1)));
    });
    editMenu->addAction(undoAction);
    editMenu->addAction(redoAction);
}

void MainWindow::createDecideMenu()
{
    QMenu* decideMenu = menuBar()->addMenu(tr("&Decide"));
    m_groupActions.append(addShortcutAction(decideMenu, tr("Keep"), {Qt::Key_K}, [this] { decideCurrentPhoto(Decision::Keep); }));
    m_groupActions.append(addShortcutAction(decideMenu, tr("Reject"), {Qt::Key_X}, [this] { decideCurrentPhoto(Decision::Reject); }));
    m_groupActions.append(addShortcutAction(decideMenu, tr("Cycle Undecided / Keep / Reject"), {Qt::Key_Space},
                                            [this] { cycleCurrentDecision(); }));
    m_duelActions.append(addShortcutAction(decideMenu, tr("Right Wins: Reject Left, Lock Right"), {Qt::Key_W},
                                           [this] { rightWins(); }));
    decideMenu->addSeparator();
    QMenu* keepOnlyMenu = decideMenu->addMenu(tr("Keep Only Photo N, Reject Others, Next Group"));
    m_groupActions.append(keepOnlyMenu->menuAction());
    for (int position = 0; position < numberedPhotoCount; ++position) {
        const auto key = static_cast<Qt::Key>(Qt::Key_1 + position);
        m_keepOnlyActions.append(addShortcutAction(keepOnlyMenu, tr("Photo %1").arg(position + 1), {key, Qt::KeypadModifier | key},
                                                   [this, position] { keepOnlyPhoto(position); }));
    }
    m_groupActions.append(addShortcutAction(decideMenu, tr("Keep Suggested ★, Reject Others, Next Group"),
                                            {Qt::Key_Return, Qt::Key_Enter}, [this] { keepSuggestedPhoto(); }));
    m_groupActions.append(addShortcutAction(decideMenu, tr("Keep Undecided, Next Group"), {Qt::SHIFT | Qt::Key_K},
                                            [this] { decideUndecidedPhotos(Decision::Keep); }));
    m_groupActions.append(addShortcutAction(decideMenu, tr("Reject Undecided, Next Group"), {Qt::SHIFT | Qt::Key_X},
                                            [this] { decideUndecidedPhotos(Decision::Reject); }));
}

void MainWindow::createNavigateMenu()
{
    QMenu* navigateMenu = menuBar()->addMenu(tr("&Navigate"));
    m_nextGroupAction = addShortcutAction(navigateMenu, tr("Next Group"), {Qt::Key_Down, Qt::Key_PageDown},
                                          [this] { moveGroupSelection(1); });
    m_previousGroupAction = addShortcutAction(navigateMenu, tr("Previous Group"), {Qt::Key_Up, Qt::Key_PageUp},
                                              [this] { moveGroupSelection(-1); });
    m_groupListActions.append(addShortcutAction(navigateMenu, tr("Next Group To Do"), {Qt::Key_N}, [this] { selectNextGroupToDo(); }));
    m_groupListActions.append(addShortcutAction(navigateMenu, tr("First Group"), {Qt::Key_Home}, [this] { selectGroup(0); }));
    m_groupListActions.append(addShortcutAction(navigateMenu, tr("Last Group"), {Qt::Key_End},
                                                [this] { selectGroup(m_groupFilter->rowCount() - 1); }));
    navigateMenu->addSeparator();
    m_groupActions.append(addShortcutAction(navigateMenu, tr("Next Photo"), {Qt::Key_Right}, [this] { m_groupView->selectNextPhoto(); }));
    m_groupActions.append(addShortcutAction(navigateMenu, tr("Previous Photo"), {Qt::Key_Left},
                                            [this] { m_groupView->selectPreviousPhoto(); }));
}

void MainWindow::createViewMenu()
{
    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    createViewModeActions(viewMenu);
    viewMenu->addSeparator();
    m_duelActions.append(addShortcutAction(viewMenu, tr("Lock Photo on the Left"), {Qt::Key_Tab},
                                           [this] { m_groupView->lockCurrentPhoto(); }));
    m_groupActions.append(addShortcutAction(viewMenu, tr("Actual Size / Fit"), {Qt::Key_Z}, [this] { m_groupView->toggleActualSize(); }));
    addShortcutAction(viewMenu, tr("Fit / Exit Full Screen"), {Qt::Key_Escape}, [this] { fitOrExitFullScreen(); });
    viewMenu->addSeparator();
    createFilterActions(viewMenu);
    viewMenu->addSeparator();
    m_overlaysAction = addShortcutAction(viewMenu, tr("Show Photo Overlays"), {Qt::Key_H},
                                         [this] { m_groupView->setOverlaysVisible(m_overlaysAction->isChecked()); });
    m_overlaysAction->setCheckable(true);
    m_overlaysAction->setChecked(true);
    m_groupActions.append(m_overlaysAction);
    m_hintBarAction = viewMenu->addAction(tr("Show Shortcut Hints"));
    m_hintBarAction->setCheckable(true);
    m_hintBarAction->setChecked(true);
    connect(m_hintBarAction, &QAction::toggled, this, &MainWindow::setHintBarVisible);
    m_fullScreenAction = viewMenu->addAction(tr("Full Screen"));
    m_fullScreenAction->setShortcut(Qt::Key_F11);
    m_fullScreenAction->setCheckable(true);
    connect(m_fullScreenAction, &QAction::toggled, this, &MainWindow::setFullScreen);
    viewMenu->addSeparator();
    m_groupingSettingsAction = addShortcutAction(viewMenu, tr("Grouping Settings…"), {Qt::Key_S}, [this] { showGroupingSettings(); });
    createThemeMenu(viewMenu);
}

void MainWindow::createViewModeActions(QMenu* viewMenu)
{
    // In the order of GroupView::ViewMode.
    QAction* duelAction = addShortcutAction(viewMenu, tr("Duel"), {Qt::Key_D},
                                            [this] { m_groupView->setViewMode(GroupView::ViewMode::Duel); });
    QAction* singleAction = addShortcutAction(viewMenu, tr("Single Photo"), {Qt::Key_F},
                                              [this] { m_groupView->setViewMode(GroupView::ViewMode::Single); });
    QAction* gridAction = addShortcutAction(viewMenu, tr("Grid"), {Qt::Key_G},
                                            [this] { m_groupView->setViewMode(GroupView::ViewMode::Grid); });
    m_viewModeActions = {duelAction, singleAction, gridAction};
    makeExclusive(m_viewModeActions);
    m_duelActions.append(duelAction);
    m_groupActions << singleAction << gridAction;
}

void MainWindow::createFilterActions(QMenu* viewMenu)
{
    m_showToDoAction = addShortcutAction(viewMenu, tr("Show Groups To Do"), {Qt::CTRL | Qt::Key_1},
                                         [this] { setGroupFilter(GroupFilterModel::Filter::ToDo); });
    m_showDoneAction = addShortcutAction(viewMenu, tr("Show Done Groups"), {Qt::CTRL | Qt::Key_2},
                                         [this] { setGroupFilter(GroupFilterModel::Filter::Done); });
    m_showAllAction = addShortcutAction(viewMenu, tr("Show All Groups"), {Qt::CTRL | Qt::Key_3},
                                        [this] { setGroupFilter(GroupFilterModel::Filter::All); });
    // In the order of GroupFilterModel::Filter.
    const QList<QAction*> filterActions{m_showToDoAction, m_showDoneAction, m_showAllAction};
    makeExclusive(filterActions);
    filterActions[static_cast<int>(m_groupFilter->filter())]->setChecked(true);
    m_folderActions.append(filterActions);
}

void MainWindow::createThemeMenu(QMenu* viewMenu)
{
    QMenu* themeMenu = viewMenu->addMenu(tr("&Theme"));
    m_themeActions = new QActionGroup(this);
    const QList<std::pair<Theme::Mode, QString>> modes{
        {Theme::Mode::System, tr("&System")},
        {Theme::Mode::Light, tr("&Light")},
        {Theme::Mode::Dark, tr("&Dark")},
    };
    for (const auto& [mode, text] : modes) {
        QAction* action = themeMenu->addAction(text);
        action->setCheckable(true);
        action->setData(static_cast<int>(mode));
        m_themeActions->addAction(action);
        connect(action, &QAction::triggered, this, [this, mode] { setThemeMode(mode); });
    }
}

void MainWindow::createHelpMenu()
{
    QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
    addShortcutAction(helpMenu, tr("Keyboard Shortcuts…"), {Qt::Key_Question, Qt::Key_F1}, [this] { showKeyboardShortcuts(); });
    helpMenu->addSeparator();
    helpMenu->addAction(tr("About Photo Duel…"), this, &MainWindow::showAbout);
    helpMenu->addAction(tr("About Qt…"), qApp, &QApplication::aboutQt);
}

void MainWindow::addMenuActionsToWindow(const QMenu& menu)
{
    // The shortcuts of a hidden menu bar stop firing: the window holds the actions too, for full screen.
    for (QAction* action : menu.actions()) {
        if (action->menu())
            addMenuActionsToWindow(*action->menu());
        else
            addAction(action);
    }
}

QAction* MainWindow::addShortcutAction(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                                       const std::function<void()>& handler)
{
    QAction* action = menu->addAction(text);
    action->setShortcuts(shortcuts);
    connect(action, &QAction::triggered, this, handler);
    return action;
}

void MainWindow::makeExclusive(const QList<QAction*>& actions)
{
    auto* group = new QActionGroup(this);
    for (QAction* action : actions) {
        action->setCheckable(true);
        group->addAction(action);
    }
}

void MainWindow::updateActionAvailability()
{
    const qsizetype photoCount = m_groupView->photoIndexes().size();
    const int rowCount = m_groupFilter->rowCount();
    const int row = currentRow();
    setActionsEnabled(m_folderActions, m_pages->currentWidget() == m_workspace);
    setActionsEnabled(m_groupListActions, rowCount > 0);
    setActionsEnabled(m_groupActions, photoCount > 0);
    setActionsEnabled(m_duelActions, m_groupView->canDuel());
    for (int position = 0; position < m_keepOnlyActions.size(); ++position)
        m_keepOnlyActions[position]->setEnabled(position < photoCount);
    m_nextGroupAction->setEnabled(row < rowCount - 1);
    m_previousGroupAction->setEnabled(row > 0);
    m_applyAction->setEnabled(m_session->count(Decision::Reject) > 0);
}

void MainWindow::setActionsEnabled(const QList<QAction*>& actions, bool enabled)
{
    for (QAction* action : actions)
        action->setEnabled(enabled);
}

void MainWindow::startAnalysis(const std::function<FolderAnalysis(const AnalysisCallbacks&)>& analysis)
{
    m_stopRequested = false;
    m_analysisStartMilliseconds = QDateTime::currentMSecsSinceEpoch();
    const AnalysisCallbacks callbacks = createAnalysisCallbacks();
    m_analysisWatcher.setFuture(QtConcurrent::run([analysis, callbacks] { return analysis(callbacks); }));
    updateEmptyState();
}

void MainWindow::stopAnalysis()
{
    // The analyzer checks the request between two batches, so this waits a fraction of a second at most.
    m_stopRequested = true;
    m_analysisWatcher.waitForFinished();
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
    const QFuture<FolderAnalysis> future = m_analysisWatcher.future();
    if (!future.isValid() || future.result().folderPath != m_analysis.folderPath)
        return;
    // Keep what the stopped analysis computed: its finished signal is dropped by the next setFuture.
    const FolderAnalysis stopped = future.result();
    m_analysis.photos = stopped.photos;
    m_analysis.exactDuplicates = stopped.exactDuplicates;
}

void MainWindow::regroup(const GroupingParameters& parameters)
{
    m_parameters = parameters;
    saveGroupingParameters();
    if (m_analysis.photos.isEmpty())
        return;
    stopAnalysis();
    m_pendingFocusPhoto = m_groupView->currentPhotoIndex();
    m_groupListModel->clearGroups();
    m_analysis.groups.clear();
    m_header->setStatus(tr("%1 photos · regrouping…").arg(m_analysis.photos.size()));
    const FolderAnalysis current = m_analysis;
    startAnalysis([current, parameters](const AnalysisCallbacks& callbacks) {
        return FolderAnalyzer(parameters).regroup(current, callbacks);
    });
}

void MainWindow::revealPendingFocus()
{
    if (!m_pendingFocusPhoto)
        return;
    if (!revealPhoto(*m_pendingFocusPhoto))
        selectGroupNearPhoto(*m_pendingFocusPhoto);
    m_pendingFocusPhoto.reset();
}

bool MainWindow::revealPhoto(qsizetype photoIndex)
{
    const int row = m_groupFilter->rowForSourceRow(m_groupListModel->rowOfPhoto(photoIndex));
    if (row < 0)
        return false;
    selectGroup(row);
    m_groupView->selectPhoto(photoIndex);
    return true;
}

void MainWindow::selectGroupNearPhoto(qsizetype photoIndex)
{
    const qint64 timestamp = m_analysis.photos[photoIndex].timestampMilliseconds();
    const int rowCount = m_groupFilter->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        const PhotoGroup group = groupAtRow(row);
        if (m_analysis.photos[group.photoIndexes.last()].timestampMilliseconds() >= timestamp) {
            selectGroup(row);
            return;
        }
    }
    selectGroup(rowCount - 1);
}

void MainWindow::chooseFolder()
{
    const QString lastFolder = QSettings().value("lastFolder").toString();
    const QString folderPath = QFileDialog::getExistingDirectory(this, tr("Open Folder"), lastFolder);
    if (!folderPath.isEmpty())
        openFolder(folderPath);
}

void MainWindow::showCurrentPhotoInExplorer()
{
    const std::optional<qsizetype> photoIndex = m_groupView->currentPhotoIndex();
    if (!photoIndex)
        return;
    // Explorer reads "/select," and the path as one argument: quoting it by hand keeps commas in the path.
    const QString nativePath = QDir::toNativeSeparators(m_analysis.photos[*photoIndex].file.path);
    QProcess explorer;
    explorer.setProgram("explorer.exe");
    explorer.setNativeArguments(QString("/select,\"%1\"").arg(nativePath));
    if (!explorer.startDetached())
        m_toast->showMessage(tr("Could not open Explorer"));
}

void MainWindow::showGroupingSettings()
{
    GroupingDialog dialog(m_parameters, this);
    connect(&dialog, &GroupingDialog::parametersChanged, this, &MainWindow::regroup);
    dialog.exec();
}

void MainWindow::showKeyboardShortcuts()
{
    ShortcutDialog dialog(*menuBar(), this);
    dialog.exec();
}

void MainWindow::showAbout()
{
    const QString repository = "https://github.com/torresflo/Photo-Duel";
    QMessageBox::about(this, tr("About Photo Duel"),
                       tr("<h3>Photo Duel %1</h3>"
                          "<p>Groups the similar photos of a folder, then lets you keep the best of each group "
                          "from the keyboard.</p>"
                          "<p>Released under the GNU General Public License v3.0. Built with Qt %2.</p>"
                          "<p><a href=\"%3\">%3</a></p>")
                           .arg(QApplication::applicationVersion(), qVersion(), repository));
}

AnalysisCallbacks MainWindow::createAnalysisCallbacks()
{
    // Callbacks run on the analysis thread: each one forwards its data to the GUI thread.
    AnalysisCallbacks callbacks;
    callbacks.photosRead = [this](const QList<PhotoRecord>& photos) {
        QMetaObject::invokeMethod(this, [this, photos] { showPhotos(photos); }, Qt::QueuedConnection);
    };
    callbacks.groupsFound = [this](const QList<PhotoGroup>& groups) {
        QMetaObject::invokeMethod(this, [this, groups] { appendGroups(groups); }, Qt::QueuedConnection);
    };
    callbacks.sharpnessScored = [this](const QHash<qsizetype, double>& sharpnessByPhoto) {
        QMetaObject::invokeMethod(this, [this, sharpnessByPhoto] { applySharpness(sharpnessByPhoto); }, Qt::QueuedConnection);
    };
    callbacks.progressChanged = [this](AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos) {
        QMetaObject::invokeMethod(
            this, [this, step, processedPhotos, totalPhotos] { showProgress(step, processedPhotos, totalPhotos); },
            Qt::QueuedConnection);
    };
    callbacks.isStopRequested = [this] { return m_stopRequested.load(); };
    return callbacks;
}

void MainWindow::showPhotos(const QList<PhotoRecord>& photos)
{
    m_analysis.photos = photos;
    m_analysis.groups.clear();
    m_undoStack->clear();
    m_session->open(m_analysis.folderPath, m_analysis.photos);
    m_coverThumbnails->setPhotos(m_analysis.photos);
    m_images->setPhotos(m_analysis.photos);
    m_groupListModel->setPhotos(&m_analysis.photos);
    m_groupView->setPhotos(&m_analysis.photos);
    m_header->setStatus(tr("%1 photos · comparing…").arg(photos.size()));
    m_header->showAnalysisProgress(0, photos.size());
    m_photoLabel->clear();
    updateDecisionSummary();
}

void MainWindow::appendGroups(const QList<PhotoGroup>& groups)
{
    m_groupListModel->appendGroups(groups);
    if (m_pendingFocusPhoto && revealPhoto(*m_pendingFocusPhoto))
        m_pendingFocusPhoto.reset();
    else if (!m_pendingFocusPhoto && !m_groupList->currentIndex().isValid())
        selectGroup(0);
    updateDecisionSummary();
}

void MainWindow::applySharpness(const QHash<qsizetype, double>& sharpnessByPhoto)
{
    for (auto entry = sharpnessByPhoto.cbegin(); entry != sharpnessByPhoto.cend(); ++entry)
        m_analysis.photos[entry.key()].sharpness = entry.value();
    m_groupView->update();
}

void MainWindow::showProgress(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos)
{
    const QString stepText = step == AnalysisStep::Grouping ? tr("comparing…") : tr("scoring sharpness…");
    m_header->setStatus(tr("%1 photos · %2").arg(m_analysis.photos.size()).arg(stepText));
    m_header->showAnalysisProgress(processedPhotos, totalPhotos);
    if (step == AnalysisStep::Grouping && processedPhotos == totalPhotos)
        revealPendingFocus();
}

void MainWindow::finishAnalysis()
{
    if (m_analysisWatcher.isRunning())
        return;
    m_analysis = m_analysisWatcher.result();
    revealPendingFocus();
    m_groupView->update();
    m_header->hideAnalysisProgress();
    updateEmptyState();

    qsizetype groupedPhotos = 0;
    for (const PhotoGroup& group : std::as_const(m_analysis.groups))
        groupedPhotos += group.photoIndexes.size();
    const double elapsedSeconds = (QDateTime::currentMSecsSinceEpoch() - m_analysisStartMilliseconds) / 1000.0;
    m_header->setStatus(tr("%1 photos · %2 groups (%3 photos) · analyzed in %4 s")
                            .arg(m_analysis.photos.size())
                            .arg(m_analysis.groups.size())
                            .arg(groupedPhotos)
                            .arg(elapsedSeconds, 0, 'f', 1));
}

PhotoGroup MainWindow::groupAtRow(int row) const
{
    return m_groupListModel->group(m_groupFilter->sourceRow(row));
}

int MainWindow::currentGroupNumber() const
{
    return m_groupFilter->sourceRow(currentRow()) + 1;
}

int MainWindow::currentRow() const
{
    return m_groupList->currentIndex().row();
}

void MainWindow::selectGroup(int row)
{
    if (row >= 0 && row < m_groupFilter->rowCount())
        m_groupList->setCurrentIndex(m_groupFilter->index(row, 0));
}

void MainWindow::moveGroupSelection(int offset)
{
    selectGroup(currentRow() + offset);
}

void MainWindow::selectNextGroupToDo()
{
    selectGroup(nextGroupToDoRow());
}

void MainWindow::advanceToNextGroup()
{
    const int row = nextGroupToDoRow();
    if (row >= 0) {
        selectGroup(row);
    } else if (m_groupFilter->filter() == GroupFilterModel::Filter::ToDo) {
        // The last group to do is finished: the list empties and shows that every group is done.
        m_groupFilter->refresh(-1);
        updateEmptyState();
    } else {
        selectGroup(currentRow() + 1);
    }
}

int MainWindow::nextGroupToDoRow() const
{
    const int rowCount = m_groupFilter->rowCount();
    for (int step = 1; step <= rowCount; ++step) {
        const int row = (currentRow() + step) % rowCount;
        if (!m_session->isDone(groupAtRow(row)))
            return row;
    }
    return -1;
}

void MainWindow::showGroup(const QModelIndex& current)
{
    const int row = current.isValid() ? current.row() : -1;
    m_images->cancelPendingRequests();
    m_groupView->setGroup(groupAtRow(row));
    m_groupList->scrollTo(current);
    prefetchNeighborGroups(row);
    updateEmptyState();
    // Deferred, since rows must not be removed while the selection model notifies the change.
    QMetaObject::invokeMethod(this, &MainWindow::refreshGroupFilter, Qt::QueuedConnection);
}

void MainWindow::refreshGroupFilter()
{
    const QModelIndex current = m_groupList->currentIndex();
    m_groupFilter->refresh(current.isValid() ? m_groupFilter->sourceRow(current.row()) : -1);
    if (m_groupList->currentIndex().isValid())
        m_groupList->scrollTo(m_groupList->currentIndex());
    updateEmptyState();
}

void MainWindow::prefetchNeighborGroups(int row)
{
    for (const int offset : {1, 2, -1}) {
        const PhotoGroup group = groupAtRow(row + offset);
        const ImageLevel level = m_groupView->levelForGroupSize(group.photoIndexes.size());
        for (const qsizetype photoIndex : group.photoIndexes)
            m_images->request(photoIndex, ImageLevel::Thumbnail, RequestPriority::Prefetch);
        for (const qsizetype photoIndex : group.photoIndexes)
            m_images->request(photoIndex, level, RequestPriority::Prefetch);
    }
}

void MainWindow::setGroupFilter(GroupFilterModel::Filter filter)
{
    const int sourceRow = m_groupFilter->sourceRow(currentRow());
    m_groupFilter->setFilter(filter);
    selectClosestGroup(sourceRow);
    updateEmptyState();
}

void MainWindow::selectClosestGroup(int sourceRow)
{
    const int rowCount = m_groupFilter->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        if (m_groupFilter->sourceRow(row) >= sourceRow) {
            selectGroup(row);
            return;
        }
    }
    selectGroup(rowCount - 1);
}

void MainWindow::showViewMode(GroupView::ViewMode mode)
{
    m_viewModeActions[static_cast<int>(mode)]->setChecked(true);
    updateActionAvailability();
}

void MainWindow::decideCurrentPhoto(Decision decision)
{
    const std::optional<qsizetype> photoIndex = m_groupView->currentPhotoIndex();
    if (!photoIndex)
        return;
    applyDecisions({{*photoIndex, decision}}, decision == Decision::Keep ? tr("Keep") : tr("Reject"));
    // In a duel, a rejected challenger is already replaced; a kept one stays until moved past.
    if (m_groupView->championPhotoIndex() && m_groupView->currentPhotoIndex() == photoIndex)
        m_groupView->selectNextPhoto();
}

void MainWindow::cycleCurrentDecision()
{
    const std::optional<qsizetype> photoIndex = m_groupView->currentPhotoIndex();
    if (!photoIndex)
        return;
    const Decision current = m_session->decision(*photoIndex);
    const Decision next = current == Decision::Undecided ? Decision::Keep
                          : current == Decision::Keep    ? Decision::Reject
                                                         : Decision::Undecided;
    applyDecisions({{*photoIndex, next}}, tr("Change Decision"));
}

void MainWindow::keepOnlyPhoto(qsizetype position)
{
    const QList<qsizetype>& photoIndexes = m_groupView->photoIndexes();
    if (position >= photoIndexes.size())
        return;
    QHash<qsizetype, Decision> decisions;
    for (qsizetype other = 0; other < photoIndexes.size(); ++other)
        decisions.insert(photoIndexes[other], other == position ? Decision::Keep : Decision::Reject);
    applyDecisions(decisions, tr("Keep Only Photo %1").arg(position + 1));
    m_toast->showMessage(tr("Group %1: photo %2 kept, %3 rejected")
                             .arg(currentGroupNumber())
                             .arg(position + 1)
                             .arg(countText(photoIndexes.size() - 1, tr("other"), tr("others"))));
    advanceToNextGroup();
}

void MainWindow::keepSuggestedPhoto()
{
    const std::optional<qsizetype> best = BestPhotoPicker::bestPhoto(m_analysis.photos, m_groupView->photoIndexes());
    if (!best) {
        m_toast->showMessage(tr("No suggestion yet: sharpness is still being scored"));
        return;
    }
    keepOnlyPhoto(m_groupView->photoIndexes().indexOf(*best));
}

void MainWindow::decideUndecidedPhotos(Decision decision)
{
    if (m_groupView->photoIndexes().isEmpty())
        return;
    QHash<qsizetype, Decision> decisions;
    for (const qsizetype photoIndex : m_groupView->photoIndexes()) {
        if (m_session->decision(photoIndex) == Decision::Undecided)
            decisions.insert(photoIndex, decision);
    }
    applyDecisions(decisions, decision == Decision::Keep ? tr("Keep Undecided") : tr("Reject Undecided"));
    const QString photos = countText(decisions.size(), tr("undecided photo"), tr("undecided photos"));
    m_toast->showMessage(tr("Group %1: %2 %3")
                             .arg(currentGroupNumber())
                             .arg(photos, decision == Decision::Keep ? tr("kept") : tr("rejected")));
    advanceToNextGroup();
}

void MainWindow::rightWins()
{
    const std::optional<qsizetype> champion = m_groupView->championPhotoIndex();
    if (!champion) {
        m_toast->showMessage(tr("Press D to compare two photos"));
        return;
    }
    if (m_groupView->currentPhotoIndex() == champion)
        return;
    applyDecisions({{*champion, Decision::Reject}}, tr("Right Wins"));
    m_groupView->lockCurrentPhoto();
}

void MainWindow::applyDecisions(const QHash<qsizetype, Decision>& decisions, const QString& text)
{
    auto command = std::make_unique<DecisionCommand>(*m_session, decisions, text);
    if (command->changesAnything())
        m_undoStack->push(command.release());
}

void MainWindow::revealCommand(int commandIndex)
{
    const auto* command = dynamic_cast<const DecisionCommand*>(m_undoStack->command(commandIndex));
    if (!command)
        return;
    // The changed group may be filtered out (or newly matching): it is pinned so it can be shown.
    const qsizetype photoIndex = command->photoIndexes().first();
    m_groupFilter->refresh(m_groupListModel->rowOfPhoto(photoIndex));
    revealPhoto(photoIndex);
}

void MainWindow::moveRejectedPhotosToTrash()
{
    if (m_analysisWatcher.isRunning()) {
        m_toast->showMessage(tr("Wait for the analysis to finish"));
        return;
    }
    const TrashPlan plan = TrashPlan::create(m_analysis.photos, m_groupListModel->groups(), *m_session);
    if (plan.photoIndexes.isEmpty()) {
        m_toast->showMessage(tr("No rejected photos"));
        return;
    }
    if (!RecycleBin::isAvailable(m_analysis.folderPath)) {
        QMessageBox::warning(this, tr("Recycle Bin"),
                             tr("This folder is on a drive without Recycle Bin (network or removable drive). "
                                "Photo Duel never deletes files permanently, so nothing was moved."));
        return;
    }
    if (!confirmTrash(plan))
        return;

    const TrashReport report = runTrash(plan);
    m_undoStack->clear();
    QHash<qsizetype, Decision> forgotten;
    for (const qsizetype photoIndex : report.movedPhotoIndexes)
        forgotten.insert(photoIndex, Decision::Undecided);
    m_session->setDecisions(forgotten);
    reportTrash(report);
    if (!report.movedPhotoIndexes.isEmpty())
        openFolder(m_analysis.folderPath);
}

bool MainWindow::confirmTrash(const TrashPlan& plan)
{
    QMessageBox box(QMessageBox::Question, tr("Apply Decisions"),
                    tr("Move %1 (%2) to the Recycle Bin?")
                        .arg(countText(plan.photoIndexes.size(), tr("rejected photo"), tr("rejected photos")),
                             QLocale().formattedDataSize(plan.totalBytes)),
                    QMessageBox::Cancel, this);
    QPushButton* moveButton = box.addButton(tr("Move to Recycle Bin"), QMessageBox::AcceptRole);
    box.setDefaultButton(moveButton);

    QString information = tr("The other %1 of the folder are not touched. Moved photos can be restored from the Recycle Bin.")
                              .arg(countText(plan.untouchedPhotoCount, tr("photo"), tr("photos")));
    if (plan.fullyRejectedGroupCount > 0)
        information += "\n\n" + tr("Warning: every photo is rejected in %1.")
                                     .arg(countText(plan.fullyRejectedGroupCount, tr("group"), tr("groups")));
    box.setInformativeText(information);
    QStringList fileNames;
    for (const qsizetype photoIndex : plan.photoIndexes)
        fileNames.append(fileName(photoIndex));
    box.setDetailedText(fileNames.join("\n"));
    box.exec();
    return box.clickedButton() == moveButton;
}

TrashReport MainWindow::runTrash(const TrashPlan& plan)
{
    QProgressDialog progress(tr("Moving rejected photos to the Recycle Bin…"), tr("Stop"), 0,
                             static_cast<int>(plan.photoIndexes.size()), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    const TrashOperation operation(&RecycleBin::moveToTrash);
    return operation.run(m_analysis.photos, plan.photoIndexes, [&progress](qsizetype processed, qsizetype) {
        progress.setValue(static_cast<int>(processed));
        return !progress.wasCanceled();
    });
}

void MainWindow::reportTrash(const TrashReport& report)
{
    QString moved = tr("%1 (%2) moved to the Recycle Bin")
                        .arg(countText(report.movedPhotoIndexes.size(), tr("photo"), tr("photos")),
                             QLocale().formattedDataSize(report.movedBytes));
    if (report.stopped)
        moved += tr(", stopped before the end");
    if (report.failures.isEmpty()) {
        m_toast->showMessage(moved, 6000);
        return;
    }
    QMessageBox box(QMessageBox::Warning, tr("Recycle Bin"),
                    tr("%1 could not be moved to the Recycle Bin.")
                        .arg(countText(report.failures.size(), tr("photo"), tr("photos"))),
                    QMessageBox::Ok, this);
    const QString stayRejected = tr("Photos that could not be moved stay rejected.");
    box.setInformativeText(report.movedPhotoIndexes.isEmpty() ? stayRejected : moved + ". " + stayRejected);
    QStringList lines;
    for (const TrashFailure& failure : report.failures)
        lines.append(QString("%1: %2").arg(fileName(failure.photoIndex), failure.reason));
    box.setDetailedText(lines.join("\n"));
    box.exec();
}

QString MainWindow::fileName(qsizetype photoIndex) const
{
    return QFileInfo(m_analysis.photos[photoIndex].file.path).fileName();
}

QString MainWindow::countText(qsizetype count, const QString& singular, const QString& plural)
{
    return QString("%1 %2").arg(count).arg(count == 1 ? singular : plural);
}

void MainWindow::showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count)
{
    const PhotoRecord& photo = m_analysis.photos[photoIndex];
    QStringList parts{QString("%1/%2").arg(position + 1).arg(count), fileName(photoIndex)};
    const QSize pixelSize = photo.orientedPixelSize();
    if (!pixelSize.isEmpty())
        parts.append(QString("%1 × %2").arg(pixelSize.width()).arg(pixelSize.height()));
    parts.append(QLocale().formattedDataSize(photo.file.size));
    const QString exposure = describeExposure(photo.metadata);
    if (!exposure.isEmpty())
        parts.append(exposure);
    m_photoLabel->setText(parts.join(" · "));
}

void MainWindow::updateDecisionSummary()
{
    const QList<PhotoGroup>& groups = m_groupListModel->groups();
    const auto doneGroups = std::count_if(groups.cbegin(), groups.cend(),
                                          [this](const PhotoGroup& group) { return m_session->isDone(group); });
    m_filterControl->setSegmentText(static_cast<int>(GroupFilterModel::Filter::ToDo), tr("To do  %1").arg(groups.size() - doneGroups));
    m_filterControl->setSegmentText(static_cast<int>(GroupFilterModel::Filter::Done), tr("Done  %1").arg(doneGroups));
    m_filterControl->setSegmentText(static_cast<int>(GroupFilterModel::Filter::All), tr("All  %1").arg(groups.size()));
    m_header->setGroupProgress(doneGroups, groups.size());
    m_header->setDecisionCounts(m_session->count(Decision::Keep), m_session->count(Decision::Reject));
    updateEmptyState();
}

void MainWindow::updateEmptyState()
{
    updateActionAvailability();
    if (m_groupFilter->rowCount() > 0) {
        m_viewStack->setCurrentWidget(m_groupView);
        return;
    }
    showEmptyState();
    m_viewStack->setCurrentWidget(m_emptyState);
}

void MainWindow::showEmptyState()
{
    if (m_analysisWatcher.isRunning())
        m_emptyState->setContent(tr("Looking for similar photos…"), tr("Groups appear here as soon as they are found."));
    else if (m_analysis.photos.isEmpty())
        m_emptyState->setContent(tr("No photos in this folder"),
                                 tr("Photo Duel reads the JPEG and PNG photos at the top level of the folder."), {m_openAction});
    else if (m_groupListModel->rowCount() == 0)
        m_emptyState->setContent(tr("No similar photos found"),
                                 tr("No two photos of this folder are close enough to be grouped. "
                                    "Loosen the grouping settings to find more."),
                                 {m_groupingSettingsAction});
    else if (m_groupFilter->filter() == GroupFilterModel::Filter::Done)
        m_emptyState->setContent(tr("No group done yet"), tr("A group is done once each of its photos is kept or rejected."),
                                 {m_showToDoAction});
    else
        showAllGroupsDoneState();
}

void MainWindow::showAllGroupsDoneState()
{
    const qsizetype rejected = m_session->count(Decision::Reject);
    if (rejected == 0) {
        m_emptyState->setContent(tr("Every group is done"), tr("No photo is rejected, so nothing needs to be applied."),
                                 {m_showAllAction});
        return;
    }
    m_emptyState->setContent(tr("Every group is done"),
                             tr("Apply your decisions to move the %1 to the Recycle Bin.")
                                 .arg(countText(rejected, tr("rejected photo"), tr("rejected photos"))),
                             {m_applyAction, m_showAllAction});
}

QString MainWindow::describeExposure(const PhotoMetadata& metadata) const
{
    QStringList parts;
    if (metadata.exposureTimeSeconds && *metadata.exposureTimeSeconds > 0) {
        const double seconds = *metadata.exposureTimeSeconds;
        parts.append(seconds < 1.0 ? QString("1/%1 s").arg(std::round(1.0 / seconds)) : QString("%1 s").arg(seconds, 0, 'f', 1));
    }
    if (metadata.apertureFNumber)
        parts.append(QString("f/%1").arg(*metadata.apertureFNumber, 0, 'f', 1));
    if (metadata.isoSensitivity)
        parts.append(QString("ISO %1").arg(*metadata.isoSensitivity));
    if (metadata.focalLengthMillimeters)
        parts.append(QString("%1 mm").arg(*metadata.focalLengthMillimeters, 0, 'f', 1));
    return parts.join(" · ");
}
