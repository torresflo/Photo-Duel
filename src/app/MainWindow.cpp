#include "MainWindow.h"

#include "BestPhotoPicker.h"
#include "CullingSession.h"
#include "DecisionCommand.h"
#include "DecisionStore.h"
#include "GroupListModel.h"
#include "GroupView.h"
#include "GroupingDialog.h"
#include "PhotoImageCache.h"
#include "RecycleBin.h"
#include "ShortcutDialog.h"
#include "ThumbnailCache.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QListView>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QtConcurrent>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Photo-Duel");
    resize(1400, 900);

    m_coverThumbnails = new ThumbnailCache(QSize(128, 128), PhotoImageLoader::Source::PreferEmbedded, 64 * 1024 * 1024, this);
    m_images = new PhotoImageCache(imageCacheBytes, this);
    m_session = new CullingSession(this);
    m_undoStack = new QUndoStack(this);
    m_groupListModel = new GroupListModel(*m_coverThumbnails, *m_session, this);
    m_groupFilter = new GroupFilterModel(*m_groupListModel, *m_session, this);

    createViews();
    createStatusBar();
    createMenus();
    restoreSettings();
    connect(&m_analysisWatcher, &QFutureWatcher<FolderAnalysis>::finished, this, &MainWindow::finishAnalysis);
    connect(m_session, &CullingSession::decisionsChanged, this, &MainWindow::updateDecisionSummary);
    connect(m_session, &CullingSession::saveFailed, this, [this] {
        const QString path = FolderDatabase::filePath(m_analysis.folderPath, DecisionStore::fileName);
        statusBar()->showMessage(tr("Could not save decisions in %1").arg(QDir::toNativeSeparators(path)), 5000);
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
    setWindowTitle(QString("Photo-Duel — %1").arg(folderPath));
    m_statusLabel->setText(tr("Reading %1…").arg(folderPath));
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
    const QSettings settings;
    restoreGeometry(settings.value("window/geometry").toByteArray());
    m_splitter->restoreState(settings.value("window/splitter").toByteArray());
    const GroupingParameters defaults;
    m_parameters.maximumTimeGapMilliseconds =
        settings.value("grouping/maximumTimeGapMilliseconds", defaults.maximumTimeGapMilliseconds).toLongLong();
    m_parameters.maximumDistanceMeters = settings.value("grouping/maximumDistanceMeters", defaults.maximumDistanceMeters).toDouble();
    m_parameters.maximumHashDistance = settings.value("grouping/maximumHashDistance", defaults.maximumHashDistance).toInt();
    m_parameters.maximumColorDifferencePercent =
        settings.value("grouping/maximumColorDifferencePercent", defaults.maximumColorDifferencePercent).toInt();
    m_parameters.maximumZoomRatio = settings.value("grouping/maximumZoomRatio", defaults.maximumZoomRatio).toDouble();
    m_parameters.splitsOrientations = settings.value("grouping/splitsOrientations", defaults.splitsOrientations).toBool();
    m_parameters.splitsCamerasAndLenses =
        settings.value("grouping/splitsCamerasAndLenses", defaults.splitsCamerasAndLenses).toBool();
}

void MainWindow::saveGroupingParameters() const
{
    QSettings settings;
    settings.setValue("grouping/maximumTimeGapMilliseconds", m_parameters.maximumTimeGapMilliseconds);
    settings.setValue("grouping/maximumDistanceMeters", m_parameters.maximumDistanceMeters);
    settings.setValue("grouping/maximumHashDistance", m_parameters.maximumHashDistance);
    settings.setValue("grouping/maximumColorDifferencePercent", m_parameters.maximumColorDifferencePercent);
    settings.setValue("grouping/maximumZoomRatio", m_parameters.maximumZoomRatio);
    settings.setValue("grouping/splitsOrientations", m_parameters.splitsOrientations);
    settings.setValue("grouping/splitsCamerasAndLenses", m_parameters.splitsCamerasAndLenses);
}

void MainWindow::createViews()
{
    m_groupView = new GroupView(*m_images, *m_session);

    m_splitter = new QSplitter;
    m_splitter->addWidget(createGroupPanel());
    m_splitter->addWidget(m_groupView);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({300, 1100});
    setCentralWidget(m_splitter);
    m_groupView->setFocus();

    connect(m_groupList->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::showGroup);
    connect(m_groupView, &GroupView::currentPhotoChanged, this, &MainWindow::showPhotoInformation);
}

QWidget* MainWindow::createGroupPanel()
{
    m_filterBox = new QComboBox;
    m_filterBox->addItems({tr("To do"), tr("Done"), tr("All groups")});
    m_filterBox->setFocusPolicy(Qt::NoFocus);
    connect(m_filterBox, &QComboBox::activated, this,
            [this](int index) { setGroupFilter(static_cast<GroupFilterModel::Filter>(index)); });

    m_groupList = new QListView;
    m_groupList->setModel(m_groupFilter);
    m_groupList->setIconSize(GroupListModel::coverSize);
    m_groupList->setUniformItemSizes(true);
    m_groupList->setSpacing(2);
    m_groupList->setFocusPolicy(Qt::NoFocus);
    m_groupList->setStyleSheet("QListView::item:selected { background: palette(highlight); color: palette(highlighted-text); }");

    auto* panel = new QWidget;
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_filterBox);
    layout->addWidget(m_groupList);
    return panel;
}

void MainWindow::createStatusBar()
{
    m_statusLabel = new QLabel(tr("Open a folder to start (Ctrl+O)"));
    m_photoLabel = new QLabel;
    m_decisionLabel = new QLabel;
    m_progressBar = new QProgressBar;
    m_progressBar->setMaximumWidth(240);
    m_progressBar->setVisible(false);
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addWidget(m_photoLabel, 2);
    statusBar()->addPermanentWidget(m_decisionLabel);
    statusBar()->addPermanentWidget(m_progressBar);
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(tr("&Open Folder…"), QKeySequence::Open, this, &MainWindow::chooseFolder);
    addShortcutAction(fileMenu, tr("&Apply Decisions…"),
                      {Qt::CTRL | Qt::Key_Return, Qt::CTRL | Qt::Key_Enter}, [this] { moveRejectedPhotosToTrash(); });
    fileMenu->addSeparator();
    fileMenu->addAction(tr("&Quit"), QKeySequence(Qt::CTRL | Qt::Key_Q), this, &QWidget::close);

    createEditMenu();
    createDecideMenu();
    createNavigateMenu();
    createViewMenu();
}

void MainWindow::createEditMenu()
{
    QMenu* editMenu = menuBar()->addMenu(tr("&Edit"));
    // The stack's own connection runs first, so the command index already points past the change.
    QAction* undoAction = m_undoStack->createUndoAction(this, tr("&Undo"));
    undoAction->setShortcuts(QKeySequence::Undo);
    connect(undoAction, &QAction::triggered, this, [this] { revealCommand(m_undoStack->index()); });
    QAction* redoAction = m_undoStack->createRedoAction(this, tr("&Redo"));
    redoAction->setShortcuts(QKeySequence::Redo);
    connect(redoAction, &QAction::triggered, this, [this] { revealCommand(m_undoStack->index() - 1); });
    editMenu->addAction(undoAction);
    editMenu->addAction(redoAction);
}

void MainWindow::createDecideMenu()
{
    QMenu* decideMenu = menuBar()->addMenu(tr("&Decide"));
    addShortcutAction(decideMenu, tr("Keep"), {Qt::Key_K}, [this] { decideCurrentPhoto(Decision::Keep); });
    addShortcutAction(decideMenu, tr("Reject"), {Qt::Key_X}, [this] { decideCurrentPhoto(Decision::Reject); });
    addShortcutAction(decideMenu, tr("Cycle Undecided / Keep / Reject"), {Qt::Key_Space}, [this] { cycleCurrentDecision(); });
    decideMenu->addSeparator();
    QMenu* keepOnlyMenu = decideMenu->addMenu(tr("Keep Only Photo N, Reject Others, Next Group"));
    for (int position = 0; position < numberedPhotoCount; ++position) {
        const auto key = static_cast<Qt::Key>(Qt::Key_1 + position);
        addShortcutAction(keepOnlyMenu, tr("Photo %1").arg(position + 1), {key, Qt::KeypadModifier | key},
                          [this, position] { keepOnlyPhoto(position); });
    }
    addShortcutAction(decideMenu, tr("Keep Suggested ★, Reject Others, Next Group"), {Qt::Key_Return, Qt::Key_Enter},
                      [this] { keepSuggestedPhoto(); });
    addShortcutAction(decideMenu, tr("Keep Undecided, Next Group"), {Qt::SHIFT | Qt::Key_K},
                      [this] { decideUndecidedPhotos(Decision::Keep); });
    addShortcutAction(decideMenu, tr("Reject Undecided, Next Group"), {Qt::SHIFT | Qt::Key_X},
                      [this] { decideUndecidedPhotos(Decision::Reject); });
}

void MainWindow::createNavigateMenu()
{
    QMenu* navigateMenu = menuBar()->addMenu(tr("&Navigate"));
    addShortcutAction(navigateMenu, tr("Next Group"), {Qt::Key_Down, Qt::Key_PageDown}, [this] { moveGroupSelection(1); });
    addShortcutAction(navigateMenu, tr("Previous Group"), {Qt::Key_Up, Qt::Key_PageUp}, [this] { moveGroupSelection(-1); });
    addShortcutAction(navigateMenu, tr("Next Group To Do"), {Qt::Key_N}, [this] { selectNextGroupToDo(); });
    addShortcutAction(navigateMenu, tr("First Group"), {Qt::Key_Home}, [this] { selectGroup(0); });
    addShortcutAction(navigateMenu, tr("Last Group"), {Qt::Key_End}, [this] { selectGroup(m_groupFilter->rowCount() - 1); });
    navigateMenu->addSeparator();
    addShortcutAction(navigateMenu, tr("Next Photo"), {Qt::Key_Right}, [this] { m_groupView->selectNextPhoto(); });
    addShortcutAction(navigateMenu, tr("Previous Photo"), {Qt::Key_Left}, [this] { m_groupView->selectPreviousPhoto(); });
}

void MainWindow::createViewMenu()
{
    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    addShortcutAction(viewMenu, tr("Single Photo / Grid"), {Qt::Key_F}, [this] { m_groupView->toggleSingleMode(); });
    addShortcutAction(viewMenu, tr("Actual Size / Fit"), {Qt::Key_Z}, [this] { m_groupView->toggleActualSize(); });
    addShortcutAction(viewMenu, tr("Fit"), {Qt::Key_Escape}, [this] { m_groupView->resetZoom(); });
    viewMenu->addSeparator();
    addShortcutAction(viewMenu, tr("Grouping Settings…"), {Qt::Key_G}, [this] { showGroupingSettings(); });
    addShortcutAction(viewMenu, tr("Keyboard Shortcuts…"), {Qt::Key_Question, Qt::Key_F1}, [this] { showKeyboardShortcuts(); });
    addShortcutAction(viewMenu, tr("Show Groups To Do"), {Qt::CTRL | Qt::Key_1},
                      [this] { setGroupFilter(GroupFilterModel::Filter::ToDo); });
    addShortcutAction(viewMenu, tr("Show Done Groups"), {Qt::CTRL | Qt::Key_2},
                      [this] { setGroupFilter(GroupFilterModel::Filter::Done); });
    addShortcutAction(viewMenu, tr("Show All Groups"), {Qt::CTRL | Qt::Key_3},
                      [this] { setGroupFilter(GroupFilterModel::Filter::All); });
}

void MainWindow::addShortcutAction(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                                   const std::function<void()>& handler)
{
    QAction* action = menu->addAction(text);
    action->setShortcuts(shortcuts);
    connect(action, &QAction::triggered, this, handler);
}

void MainWindow::startAnalysis(const std::function<FolderAnalysis(const AnalysisCallbacks&)>& analysis)
{
    m_stopRequested = false;
    m_analysisStartMilliseconds = QDateTime::currentMSecsSinceEpoch();
    const AnalysisCallbacks callbacks = createAnalysisCallbacks();
    m_analysisWatcher.setFuture(QtConcurrent::run([analysis, callbacks] { return analysis(callbacks); }));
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
    m_statusLabel->setText(tr("%1 photos · regrouping…").arg(m_analysis.photos.size()));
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
    m_statusLabel->setText(tr("%1 photos · comparing…").arg(photos.size()));
    m_photoLabel->clear();
    m_progressBar->setValue(0);
    m_progressBar->setVisible(true);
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
    m_statusLabel->setText(tr("%1 photos · %2").arg(m_analysis.photos.size()).arg(stepText));
    m_progressBar->setRange(0, static_cast<int>(totalPhotos));
    m_progressBar->setValue(static_cast<int>(processedPhotos));
    m_progressBar->setVisible(true);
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
    m_progressBar->setVisible(false);

    qsizetype groupedPhotos = 0;
    for (const PhotoGroup& group : std::as_const(m_analysis.groups))
        groupedPhotos += group.photoIndexes.size();
    const double elapsedSeconds = (QDateTime::currentMSecsSinceEpoch() - m_analysisStartMilliseconds) / 1000.0;
    m_statusLabel->setText(tr("%1 photos · %2 groups (%3 photos) · analyzed in %4 s")
                               .arg(m_analysis.photos.size())
                               .arg(m_analysis.groups.size())
                               .arg(groupedPhotos)
                               .arg(elapsedSeconds, 0, 'f', 1));
}

PhotoGroup MainWindow::groupAtRow(int row) const
{
    return m_groupListModel->group(m_groupFilter->sourceRow(row));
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
    selectGroup(row >= 0 ? row : currentRow() + 1);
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
    const QSignalBlocker blocker(m_filterBox);
    m_filterBox->setCurrentIndex(static_cast<int>(filter));
    selectClosestGroup(sourceRow);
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

void MainWindow::decideCurrentPhoto(Decision decision)
{
    const std::optional<qsizetype> photoIndex = m_groupView->currentPhotoIndex();
    if (photoIndex)
        applyDecisions({{*photoIndex, decision}}, decision == Decision::Keep ? tr("Keep") : tr("Reject"));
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
    advanceToNextGroup();
}

void MainWindow::keepSuggestedPhoto()
{
    const std::optional<qsizetype> best = BestPhotoPicker::bestPhoto(m_analysis.photos, m_groupView->photoIndexes());
    if (!best) {
        statusBar()->showMessage(tr("No suggestion yet: sharpness is still being scored"), 4000);
        return;
    }
    keepOnlyPhoto(m_groupView->photoIndexes().indexOf(*best));
}

void MainWindow::decideUndecidedPhotos(Decision decision)
{
    QHash<qsizetype, Decision> decisions;
    for (const qsizetype photoIndex : m_groupView->photoIndexes()) {
        if (m_session->decision(photoIndex) == Decision::Undecided)
            decisions.insert(photoIndex, decision);
    }
    applyDecisions(decisions, decision == Decision::Keep ? tr("Keep Undecided") : tr("Reject Undecided"));
    advanceToNextGroup();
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
    revealPhoto(command->photoIndexes().first());
}

void MainWindow::moveRejectedPhotosToTrash()
{
    if (m_analysisWatcher.isRunning()) {
        statusBar()->showMessage(tr("Wait for the analysis to finish"), 4000);
        return;
    }
    const TrashPlan plan = TrashPlan::create(m_analysis.photos, m_groupListModel->groups(), *m_session);
    if (plan.photoIndexes.isEmpty()) {
        statusBar()->showMessage(tr("No rejected photos"), 4000);
        return;
    }
    if (!RecycleBin::isAvailable(m_analysis.folderPath)) {
        QMessageBox::warning(this, tr("Recycle Bin"),
                             tr("This folder is on a drive without Recycle Bin (network or removable drive). "
                                "Photo-Duel never deletes files permanently, so nothing was moved."));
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
        statusBar()->showMessage(moved, 10000);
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
    m_photoLabel->setText(QString("%1/%2 · %3 · %4")
                              .arg(position + 1)
                              .arg(count)
                              .arg(QFileInfo(photo.file.path).fileName(), describeExposure(photo.metadata)));
}

void MainWindow::updateDecisionSummary()
{
    const QList<PhotoGroup>& groups = m_groupListModel->groups();
    const auto doneGroups = std::count_if(groups.cbegin(), groups.cend(),
                                          [this](const PhotoGroup& group) { return m_session->isDone(group); });
    m_filterBox->setItemText(static_cast<int>(GroupFilterModel::Filter::ToDo), tr("To do (%1)").arg(groups.size() - doneGroups));
    m_filterBox->setItemText(static_cast<int>(GroupFilterModel::Filter::Done), tr("Done (%1)").arg(doneGroups));
    m_filterBox->setItemText(static_cast<int>(GroupFilterModel::Filter::All), tr("All groups (%1)").arg(groups.size()));
    m_decisionLabel->setText(tr("✔ %1 kept · ✖ %2 rejected")
                                 .arg(m_session->count(Decision::Keep))
                                 .arg(m_session->count(Decision::Reject)));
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
