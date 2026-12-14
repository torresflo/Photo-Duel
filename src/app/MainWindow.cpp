#include "MainWindow.h"

#include "AppSettings.h"
#include "CountText.h"
#include "MainWindowUi.h"
#include "analysis/AnalysisRunner.h"
#include "analysis/PhotoDescription.h"
#include "controllers/ApplyDecisionsFlow.h"
#include "controllers/DecisionController.h"
#include "culling/CullingSession.h"
#include "culling/DecisionStore.h"
#include "dialogs/FaceDialog.h"
#include "dialogs/GroupingDialog.h"
#include "dialogs/ShortcutDialog.h"
#include "filemanager/FileManager.h"
#include "loading/PhotoImageCache.h"
#include "loading/ThumbnailCache.h"
#include "trash/SystemTrash.h"
#include "trash/TrashPlan.h"
#include "views/ComparisonView.h"
#include "views/GroupListPanel.h"
#include "widgets/EmptyStateView.h"
#include "widgets/HeaderBar.h"
#include "widgets/ShortcutHintBar.h"
#include "widgets/Toast.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QUndoStack>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Photo Duel");
    resize(1400, 900);
    setAcceptDrops(true);

    m_theme = new Theme(this);
    m_coverThumbnails = new ThumbnailCache(QSize(128, 128), PhotoImageLoader::Source::PreferEmbedded, 64 * 1024 * 1024, this);
    m_images = new PhotoImageCache(imageCacheBytes, this);
    m_session = new CullingSession(this);
    m_analysisRunner = new AnalysisRunner(this);
    m_undoStack = new QUndoStack(this);
    m_ui = std::make_unique<MainWindowUi>(*this, *m_undoStack, m_analysis.photos, *m_images, *m_coverThumbnails,
                                          *m_session);
    m_decisionController = new DecisionController(*m_session, *m_undoStack, *m_ui->comparisonView, *m_ui->groupListPanel,
                                                  *m_ui->toast, this);

    connectFileActions();
    connectEditActions();
    connectDecideActions();
    connectNavigateActions();
    connectViewActions();
    connectHelpActions();
    connectViews();
    restoreSettings();
    showWelcome();
    connectServices();
}

MainWindow::~MainWindow() = default;

void MainWindow::connectFileActions()
{
    connect(m_ui->openAction, &QAction::triggered, this, &MainWindow::chooseFolder);
    connect(m_ui->reopenAction, &QAction::triggered, this, &MainWindow::reopenLastFolder);
    connect(m_ui->showInFileManagerAction, &QAction::triggered, this, &MainWindow::showCurrentPhotoInFileManager);
    connect(m_ui->applyAction, &QAction::triggered, this, &MainWindow::moveRejectedPhotosToTrash);
    connect(m_ui->quitAction, &QAction::triggered, this, &QWidget::close);
}

void MainWindow::connectEditActions()
{
    connect(m_ui->undoAction, &QAction::triggered, m_decisionController, &DecisionController::showUndoneCommand);
    connect(m_ui->redoAction, &QAction::triggered, m_decisionController, &DecisionController::showRedoneCommand);
}

void MainWindow::connectDecideActions()
{
    DecisionController* decisions = m_decisionController;
    connect(m_ui->keepAction, &QAction::triggered, decisions, [decisions] { decisions->decideCurrentPhoto(Decision::Keep); });
    connect(m_ui->rejectAction, &QAction::triggered, decisions, [decisions] { decisions->decideCurrentPhoto(Decision::Reject); });
    connect(m_ui->cycleDecisionAction, &QAction::triggered, decisions, &DecisionController::cycleCurrentDecision);
    connect(m_ui->rightWinsAction, &QAction::triggered, decisions, &DecisionController::rightWins);
    for (int position = 0; position < m_ui->keepOnlyActions.size(); ++position)
        connect(m_ui->keepOnlyActions[position], &QAction::triggered, decisions,
                [decisions, position] { decisions->keepOnlyPhoto(position); });
    connect(m_ui->keepSuggestedAction, &QAction::triggered, decisions, &DecisionController::keepSuggestedPhoto);
    connect(m_ui->keepUndecidedAction, &QAction::triggered, decisions,
            [decisions] { decisions->decideUndecidedPhotos(Decision::Keep); });
    connect(m_ui->rejectUndecidedAction, &QAction::triggered, decisions,
            [decisions] { decisions->decideUndecidedPhotos(Decision::Reject); });
    connect(m_ui->resetGroupAction, &QAction::triggered, decisions, &DecisionController::resetGroup);
}

void MainWindow::connectNavigateActions()
{
    GroupListPanel* groups = m_ui->groupListPanel;
    connect(m_ui->nextGroupAction, &QAction::triggered, groups, [groups] { groups->moveSelection(1); });
    connect(m_ui->previousGroupAction, &QAction::triggered, groups, [groups] { groups->moveSelection(-1); });
    connect(m_ui->nextGroupToDoAction, &QAction::triggered, groups, &GroupListPanel::selectNextGroupToDo);
    connect(m_ui->firstGroupAction, &QAction::triggered, groups, [groups] { groups->selectGroup(0); });
    connect(m_ui->lastGroupAction, &QAction::triggered, groups, [groups] { groups->selectGroup(groups->rowCount() - 1); });
    connect(m_ui->nextPhotoAction, &QAction::triggered, m_ui->comparisonView, &ComparisonView::selectNextPhoto);
    connect(m_ui->previousPhotoAction, &QAction::triggered, m_ui->comparisonView, &ComparisonView::selectPreviousPhoto);
}

void MainWindow::connectViewActions()
{
    ComparisonView* view = m_ui->comparisonView;
    GroupListPanel* groups = m_ui->groupListPanel;
    // The view mode actions follow the order of ViewMode.
    for (int mode = 0; mode < m_ui->viewModeActions.size(); ++mode)
        connect(m_ui->viewModeActions[mode], &QAction::triggered, view,
                [view, mode] { view->setViewMode(static_cast<ViewMode>(mode)); });
    connect(m_ui->lockPhotoAction, &QAction::triggered, view, &ComparisonView::lockCurrentPhoto);
    connect(m_ui->actualSizeAction, &QAction::triggered, view, &ComparisonView::toggleActualSize);
    connect(m_ui->faceZoomAction, &QAction::triggered, this, &MainWindow::zoomToNextFace);
    connect(m_ui->fitOrExitFullScreenAction, &QAction::triggered, this, &MainWindow::fitOrExitFullScreen);
    connect(m_ui->showToDoAction, &QAction::triggered, groups, [groups] { groups->setFilter(GroupFilterModel::Filter::ToDo); });
    connect(m_ui->showDoneAction, &QAction::triggered, groups, [groups] { groups->setFilter(GroupFilterModel::Filter::Done); });
    connect(m_ui->showAllAction, &QAction::triggered, groups, [groups] { groups->setFilter(GroupFilterModel::Filter::All); });
    connect(m_ui->overlaysAction, &QAction::triggered, view, &ComparisonView::setOverlaysVisible);
    connect(m_ui->hintBarAction, &QAction::toggled, this, &MainWindow::setHintBarVisible);
    connect(m_ui->fullScreenAction, &QAction::toggled, this, &MainWindow::setFullScreen);
    connect(m_ui->groupingSettingsAction, &QAction::triggered, this, &MainWindow::showGroupingSettings);
    connect(m_ui->faceSettingsAction, &QAction::triggered, this, &MainWindow::showFaceSettings);
    connect(m_ui->themeActions, &QActionGroup::triggered, this,
            [this](QAction* action) { setThemeMode(static_cast<Theme::Mode>(action->data().toInt())); });
}

void MainWindow::connectHelpActions()
{
    connect(m_ui->keyboardShortcutsAction, &QAction::triggered, this, &MainWindow::showKeyboardShortcuts);
    connect(m_ui->aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
    connect(m_ui->aboutQtAction, &QAction::triggered, qApp, &QApplication::aboutQt);
}

void MainWindow::connectViews()
{
    connect(m_ui->groupListPanel, &GroupListPanel::currentGroupChanged, this, &MainWindow::showGroup);
    connect(m_ui->groupListPanel, &GroupListPanel::rowsRefreshed, this, &MainWindow::updateEmptyState);
    connect(m_ui->comparisonView, &ComparisonView::currentPhotoChanged, this, &MainWindow::showPhotoInformation);
    connect(m_ui->comparisonView, &ComparisonView::viewModeChanged, this, &MainWindow::showViewMode);
    showViewMode(m_ui->comparisonView->viewMode());
}

void MainWindow::connectServices()
{
    connect(m_analysisRunner, &AnalysisRunner::photosRead, this, &MainWindow::showPhotos);
    connect(m_analysisRunner, &AnalysisRunner::groupsFound, this, &MainWindow::appendGroups);
    connect(m_analysisRunner, &AnalysisRunner::photosScored, this, &MainWindow::applyScores);
    connect(m_analysisRunner, &AnalysisRunner::progressChanged, this, &MainWindow::showProgress);
    connect(m_analysisRunner, &AnalysisRunner::finished, this, &MainWindow::finishAnalysis);
    connect(m_session, &CullingSession::decisionsChanged, this, &MainWindow::updateDecisionSummary);
    connect(m_session, &CullingSession::saveFailed, this, [this] {
        const QString path = FolderDatabase::filePath(m_analysis.folderPath, DecisionStore::fileName);
        m_ui->toast->showMessage(tr("Could not save decisions in %1").arg(QDir::toNativeSeparators(path)), 5000);
    });
}

void MainWindow::openFolder(const QString& folderPath)
{
    stopAnalysis();
    AppSettings::setLastFolder(folderPath);
    setWindowTitle(QString("Photo Duel - %1").arg(QFileInfo(folderPath).fileName()));
    m_ui->header->setFolder(folderPath);
    m_ui->header->setStatus(tr("Reading photos…"));
    m_ui->pages->setCurrentWidget(m_ui->workspace);
    m_analysis.folderPath = folderPath;
    m_pendingFocusPhoto.reset();
    m_analysisRunner->analyze(folderPath, m_parameters, m_faceParameters.analyzesFaces);
    updateEmptyState();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    AppSettings::setWindowGeometry(saveGeometry());
    AppSettings::setSplitterState(m_ui->splitter->saveState());
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (!droppedFolder(*event).isEmpty())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event)
{
    const QString folderPath = droppedFolder(*event);
    if (folderPath.isEmpty())
        return;
    event->acceptProposedAction();
    openFolder(folderPath);
}

void MainWindow::restoreSettings()
{
    restoreGeometry(AppSettings::windowGeometry());
    m_ui->splitter->restoreState(AppSettings::splitterState());
    // The saved state includes a handle width, so the thin handle is set after restoring it.
    m_ui->splitter->setHandleWidth(1);
    m_parameters = AppSettings::groupingParameters();
    m_faceParameters = AppSettings::faceParameters();
    m_ui->comparisonView->setFaceParameters(m_faceParameters);
    m_ui->hintBarAction->setChecked(AppSettings::showsShortcutHints());
    m_ui->fullScreenAction->setChecked(isFullScreen());
    setThemeMode(AppSettings::themeMode());
}

void MainWindow::setThemeMode(Theme::Mode mode)
{
    m_theme->setMode(mode);
    AppSettings::setThemeMode(mode);
    for (QAction* action : m_ui->themeActions->actions())
        action->setChecked(action->data().toInt() == static_cast<int>(mode));
}

void MainWindow::showWelcome()
{
    QList<QAction*> actions{m_ui->openAction};
    const QFileInfo lastFolder(AppSettings::lastFolder());
    if (lastFolder.isDir()) {
        m_ui->reopenAction->setText(tr("Reopen %1").arg(lastFolder.fileName().replace('&', "&&")));
        actions.append(m_ui->reopenAction);
    }
    m_ui->welcome->setContent(tr("Photo Duel"),
                              tr("Open a folder or drop one here: its similar photos are grouped, then you keep the best of each group "
                                 "from the keyboard. Press ? to see every shortcut."),
                              actions);
    m_ui->pages->setCurrentWidget(m_ui->welcome);
    updateActionAvailability();
}

void MainWindow::reopenLastFolder()
{
    openFolder(AppSettings::lastFolder());
}

void MainWindow::setHintBarVisible(bool visible)
{
    m_ui->hintBar->setVisible(visible);
    AppSettings::setShowsShortcutHints(visible);
}

void MainWindow::setFullScreen(bool fullScreen)
{
    setWindowState(windowState().setFlag(Qt::WindowFullScreen, fullScreen));
    menuBar()->setVisible(!fullScreen);
    statusBar()->setVisible(!fullScreen);
    m_ui->groupListPanel->setVisible(!fullScreen);
}

void MainWindow::fitOrExitFullScreen()
{
    if (isFullScreen() && !m_ui->comparisonView->isZoomed())
        m_ui->fullScreenAction->setChecked(false);
    else
        m_ui->comparisonView->resetZoom();
}

void MainWindow::updateActionAvailability()
{
    const qsizetype photoCount = m_ui->comparisonView->photoIndexes().size();
    const int rowCount = m_ui->groupListPanel->rowCount();
    const int row = m_ui->groupListPanel->currentRow();
    setActionsEnabled(m_ui->folderActions, m_ui->pages->currentWidget() == m_ui->workspace);
    setActionsEnabled(m_ui->groupListActions, rowCount > 0);
    setActionsEnabled(m_ui->groupActions, photoCount > 0);
    setActionsEnabled(m_ui->duelActions, m_ui->comparisonView->canDuel());
    for (int position = 0; position < m_ui->keepOnlyActions.size(); ++position)
        m_ui->keepOnlyActions[position]->setEnabled(position < photoCount);
    m_ui->nextGroupAction->setEnabled(row < rowCount - 1);
    m_ui->previousGroupAction->setEnabled(row > 0);
    m_ui->applyAction->setEnabled(m_session->count(Decision::Reject) > 0);
}

void MainWindow::setActionsEnabled(const QList<QAction*>& actions, bool enabled)
{
    for (QAction* action : actions)
        action->setEnabled(enabled);
}

void MainWindow::stopAnalysis()
{
    const std::optional<FolderAnalysis> stopped = m_analysisRunner->stop();
    if (!stopped || stopped->folderPath != m_analysis.folderPath)
        return;
    // Keep what the stopped analysis computed: its finished signal is dropped by the next analysis.
    m_analysis.photos = stopped->photos;
    m_analysis.exactDuplicates = stopped->exactDuplicates;
}

void MainWindow::regroup(const GroupingParameters& parameters)
{
    m_parameters = parameters;
    AppSettings::setGroupingParameters(parameters);
    if (m_analysis.photos.isEmpty())
        return;
    stopAnalysis();
    m_pendingFocusPhoto = m_ui->comparisonView->currentPhotoIndex();
    m_ui->groupListPanel->clearGroups();
    m_analysis.groups.clear();
    m_ui->header->setStatus(tr("%1 photos · regrouping…").arg(m_analysis.photos.size()));
    m_analysisRunner->regroup(m_analysis, parameters, m_faceParameters.analyzesFaces);
    updateEmptyState();
}

void MainWindow::setFaceParameters(const FaceParameters& parameters)
{
    const bool analysisChanged = parameters.analyzesFaces != m_faceParameters.analyzesFaces;
    m_faceParameters = parameters;
    AppSettings::setFaceParameters(parameters);
    m_ui->comparisonView->setFaceParameters(parameters);
    // Turned on, the faces still missing are scored; turned off, a running analysis stops scoring them.
    if (analysisChanged && (parameters.analyzesFaces || m_analysisRunner->isRunning()))
        regroup(m_parameters);
}

void MainWindow::zoomToNextFace()
{
    if (!m_faceParameters.analyzesFaces)
        m_ui->toast->showMessage(tr("Face analysis is off in Face Settings"));
    else if (!m_ui->comparisonView->zoomToNextFace())
        m_ui->toast->showMessage(tr("No face found in this photo"));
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
    if (!m_ui->groupListPanel->selectGroupOfPhoto(photoIndex))
        return false;
    m_ui->comparisonView->selectPhoto(photoIndex);
    return true;
}

void MainWindow::selectGroupNearPhoto(qsizetype photoIndex)
{
    const qint64 timestamp = m_analysis.photos[photoIndex].timestampMilliseconds();
    const int rowCount = m_ui->groupListPanel->rowCount();
    for (int row = 0; row < rowCount; ++row) {
        const PhotoGroup group = m_ui->groupListPanel->groupAtRow(row);
        if (m_analysis.photos[group.photoIndexes.last()].timestampMilliseconds() >= timestamp) {
            m_ui->groupListPanel->selectGroup(row);
            return;
        }
    }
    m_ui->groupListPanel->selectGroup(rowCount - 1);
}

void MainWindow::chooseFolder()
{
    const QString folderPath = QFileDialog::getExistingDirectory(this, tr("Open Folder"), AppSettings::lastFolder());
    if (!folderPath.isEmpty())
        openFolder(folderPath);
}

QString MainWindow::droppedFolder(const QDropEvent& event) const
{
    if (m_ui->pages->currentWidget() != m_ui->welcome)
        return {};
    const QList<QUrl> urls = event.mimeData()->urls();
    if (urls.size() != 1 || !urls.first().isLocalFile())
        return {};
    const QString path = urls.first().toLocalFile();
    return QFileInfo(path).isDir() ? path : QString();
}

void MainWindow::showCurrentPhotoInFileManager()
{
    const std::optional<qsizetype> photoIndex = m_ui->comparisonView->currentPhotoIndex();
    if (!photoIndex)
        return;
    if (!FileManager::showFile(m_analysis.photos[*photoIndex].file.path))
        m_ui->toast->showMessage(tr("Could not open %1").arg(FileManager::name()));
}

void MainWindow::showGroupingSettings()
{
    GroupingDialog dialog(m_parameters, this);
    connect(&dialog, &GroupingDialog::parametersChanged, this, &MainWindow::regroup);
    dialog.exec();
}

void MainWindow::showFaceSettings()
{
    FaceDialog dialog(m_faceParameters, this);
    connect(&dialog, &FaceDialog::parametersChanged, this, &MainWindow::setFaceParameters);
    dialog.exec();
}

void MainWindow::showKeyboardShortcuts()
{
    // A held key is no action, so the menus cannot list it.
    const QString blinkKey = QKeySequence(ComparisonView::blinkKey).toString(QKeySequence::NativeText);
    const QList<ShortcutDialog::Entry> heldKeys{{tr("Blink: Swap With the Next Photo, With the Locked Photo in Duel"), blinkKey}};
    ShortcutDialog dialog(*menuBar(), heldKeys, this);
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

void MainWindow::showPhotos(const QList<PhotoRecord>& photos)
{
    m_analysis.photos = photos;
    m_analysis.groups.clear();
    m_undoStack->clear();
    m_session->open(m_analysis.folderPath, m_analysis.photos);
    m_coverThumbnails->setPhotos(m_analysis.photos);
    m_images->setPhotos(m_analysis.photos);
    m_ui->groupListPanel->clearGroups();
    m_ui->comparisonView->clear();
    m_ui->header->setStatus(tr("%1 photos · comparing…").arg(photos.size()));
    m_ui->header->showAnalysisProgress(0, photos.size());
    m_ui->photoLabel->clear();
    updateDecisionSummary();
}

void MainWindow::appendGroups(const QList<PhotoGroup>& groups)
{
    m_ui->groupListPanel->appendGroups(groups);
    if (m_pendingFocusPhoto && revealPhoto(*m_pendingFocusPhoto))
        m_pendingFocusPhoto.reset();
    else if (!m_pendingFocusPhoto && m_ui->groupListPanel->currentRow() < 0)
        m_ui->groupListPanel->selectGroup(0);
    updateDecisionSummary();
}

void MainWindow::applyScores(const QHash<qsizetype, PhotoScores>& scoresByPhoto)
{
    for (auto entry = scoresByPhoto.cbegin(); entry != scoresByPhoto.cend(); ++entry) {
        m_analysis.photos[entry.key()].sharpness = entry->sharpness;
        m_analysis.photos[entry.key()].faces = entry->faces;
    }
    m_ui->comparisonView->update();
}

void MainWindow::showProgress(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos)
{
    const QString stepText = step == AnalysisStep::Grouping ? tr("comparing…") : tr("scoring sharpness…");
    m_ui->header->setStatus(tr("%1 photos · %2").arg(m_analysis.photos.size()).arg(stepText));
    m_ui->header->showAnalysisProgress(processedPhotos, totalPhotos);
    if (step == AnalysisStep::Grouping && processedPhotos == totalPhotos)
        revealPendingFocus();
}

void MainWindow::finishAnalysis(const FolderAnalysis& analysis, qint64 elapsedMilliseconds)
{
    m_analysis = analysis;
    revealPendingFocus();
    m_ui->comparisonView->update();
    m_ui->header->hideAnalysisProgress();
    updateEmptyState();

    qsizetype groupedPhotos = 0;
    for (const PhotoGroup& group : std::as_const(m_analysis.groups))
        groupedPhotos += group.photoIndexes.size();
    const double elapsedSeconds = elapsedMilliseconds / 1000.0;
    m_ui->header->setStatus(tr("%1 photos · %2 groups (%3 photos) · analyzed in %4 s")
                                .arg(m_analysis.photos.size())
                                .arg(m_analysis.groups.size())
                                .arg(groupedPhotos)
                                .arg(elapsedSeconds, 0, 'f', 1));
}

void MainWindow::showGroup(int row)
{
    m_images->cancelPendingRequests();
    m_ui->comparisonView->setGroup(m_ui->groupListPanel->groupAtRow(row));
    prefetchNeighborGroups(row);
    updateEmptyState();
}

void MainWindow::prefetchNeighborGroups(int row)
{
    for (const int offset : {1, 2, -1})
        m_ui->comparisonView->prefetchGroup(m_ui->groupListPanel->groupAtRow(row + offset));
}

void MainWindow::showViewMode(ViewMode mode)
{
    m_ui->viewModeActions[static_cast<int>(mode)]->setChecked(true);
    updateActionAvailability();
}

void MainWindow::moveRejectedPhotosToTrash()
{
    if (m_analysisRunner->isRunning()) {
        m_ui->toast->showMessage(tr("Wait for the analysis to finish"));
        return;
    }
    const TrashPlan plan = TrashPlan::create(m_analysis.photos, m_ui->groupListPanel->groups(), *m_session);
    const std::optional<TrashReport> report = ApplyDecisionsFlow(m_analysis, *m_ui->toast, this).run(plan);
    if (!report)
        return;

    m_undoStack->clear();
    m_decisionController->forgetDecisions(report->movedPhotoIndexes);
    if (!report->movedPhotoIndexes.isEmpty())
        openFolder(m_analysis.folderPath);
}

void MainWindow::showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count)
{
    const QString summary = PhotoDescription::summary(m_analysis.photos[photoIndex]);
    m_ui->photoLabel->setText(QString("%1/%2 · %3").arg(position + 1).arg(count).arg(summary));
}

void MainWindow::updateDecisionSummary()
{
    const QList<PhotoGroup>& groups = m_ui->groupListPanel->groups();
    const auto doneGroups = std::count_if(groups.cbegin(), groups.cend(),
                                          [this](const PhotoGroup& group) { return m_session->isDone(group); });
    m_ui->groupListPanel->setGroupCounts(doneGroups, groups.size());
    m_ui->header->setGroupProgress(doneGroups, groups.size());
    m_ui->header->setDecisionCounts(m_session->count(Decision::Keep), m_session->count(Decision::Reject));
    updateEmptyState();
}

void MainWindow::updateEmptyState()
{
    updateActionAvailability();
    if (m_ui->groupListPanel->rowCount() > 0) {
        m_ui->viewStack->setCurrentWidget(m_ui->comparisonView);
        return;
    }
    showEmptyState();
    m_ui->viewStack->setCurrentWidget(m_ui->emptyState);
}

void MainWindow::showEmptyState()
{
    if (m_analysisRunner->isRunning())
        m_ui->emptyState->setContent(tr("Looking for similar photos…"), tr("Groups appear here as soon as they are found."));
    else if (m_analysis.photos.isEmpty())
        m_ui->emptyState->setContent(tr("No photos in this folder"),
                                     tr("Photo Duel reads the JPEG and PNG photos at the top level of the folder."),
                                     {m_ui->openAction});
    else if (m_ui->groupListPanel->groups().isEmpty())
        m_ui->emptyState->setContent(tr("No similar photos found"),
                                     tr("No two photos of this folder are close enough to be grouped. "
                                        "Loosen the grouping settings to find more."),
                                     {m_ui->groupingSettingsAction});
    else if (m_ui->groupListPanel->filter() == GroupFilterModel::Filter::Done)
        m_ui->emptyState->setContent(tr("No group done yet"), tr("A group is done once each of its photos is kept or rejected."),
                                     {m_ui->showToDoAction});
    else
        showAllGroupsDoneState();
}

void MainWindow::showAllGroupsDoneState()
{
    const qsizetype rejected = m_session->count(Decision::Reject);
    if (rejected == 0) {
        m_ui->emptyState->setContent(tr("Every group is done"), tr("No photo is rejected, so nothing needs to be applied."),
                                     {m_ui->showAllAction});
        return;
    }
    m_ui->emptyState->setContent(tr("Every group is done"),
                                 tr("Apply your decisions to move the %1 to the %2.")
                                     .arg(CountText::format(rejected, tr("rejected photo"), tr("rejected photos")),
                                          SystemTrash::name()),
                                 {m_ui->applyAction, m_ui->showAllAction});
}
