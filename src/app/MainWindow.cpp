#include "MainWindow.h"

#include "GroupListModel.h"
#include "GroupView.h"
#include "PhotoImageCache.h"
#include "ThumbnailCache.h"

#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QListView>
#include <QMenuBar>
#include <QProgressBar>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QtConcurrent>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Photo-Duel");
    resize(1400, 900);

    m_coverThumbnails = new ThumbnailCache(QSize(128, 128), PhotoImageLoader::Source::PreferEmbedded, 64 * 1024 * 1024, this);
    m_images = new PhotoImageCache(imageCacheBytes, this);
    m_groupListModel = new GroupListModel(*m_coverThumbnails, this);

    createViews();
    createMenus();
    connect(&m_analysisWatcher, &QFutureWatcher<FolderAnalysis>::finished, this, &MainWindow::finishAnalysis);
}

MainWindow::~MainWindow()
{
    m_analysisWatcher.waitForFinished();
}

void MainWindow::openFolder(const QString& folderPath)
{
    if (m_analysisWatcher.isRunning())
        return;
    QSettings().setValue("lastFolder", folderPath);
    setWindowTitle(QString("Photo-Duel — %1").arg(folderPath));
    m_statusLabel->setText(tr("Reading %1…").arg(folderPath));
    m_analysisStartMilliseconds = QDateTime::currentMSecsSinceEpoch();
    m_analysis.folderPath = folderPath;
    const AnalysisCallbacks callbacks = createAnalysisCallbacks();
    m_analysisWatcher.setFuture(QtConcurrent::run(
        [folderPath, callbacks] { return FolderAnalyzer().analyze(folderPath, callbacks); }));
}

void MainWindow::createViews()
{
    m_groupList = new QListView;
    m_groupList->setModel(m_groupListModel);
    m_groupList->setIconSize(GroupListModel::coverSize);
    m_groupList->setUniformItemSizes(true);
    m_groupList->setSpacing(2);
    m_groupList->setFocusPolicy(Qt::NoFocus);
    m_groupList->setStyleSheet("QListView::item:selected { background: palette(highlight); color: palette(highlighted-text); }");

    m_groupView = new GroupView(*m_images);

    auto* splitter = new QSplitter;
    splitter->addWidget(m_groupList);
    splitter->addWidget(m_groupView);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({300, 1100});
    setCentralWidget(splitter);
    m_groupView->setFocus();

    m_statusLabel = new QLabel(tr("Open a folder to start (Ctrl+O)"));
    m_photoLabel = new QLabel;
    m_progressBar = new QProgressBar;
    m_progressBar->setMaximumWidth(240);
    m_progressBar->setVisible(false);
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addWidget(m_photoLabel, 2);
    statusBar()->addPermanentWidget(m_progressBar);

    connect(m_groupList->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::showGroup);
    connect(m_groupView, &GroupView::currentPhotoChanged, this, &MainWindow::showPhotoInformation);
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(tr("&Open Folder…"), QKeySequence::Open, this, &MainWindow::chooseFolder);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);

    QMenu* navigateMenu = menuBar()->addMenu(tr("&Navigate"));
    addShortcutAction(navigateMenu, tr("Next Group"), {Qt::Key_Down, Qt::Key_PageDown}, [this] { moveGroupSelection(1); });
    addShortcutAction(navigateMenu, tr("Previous Group"), {Qt::Key_Up, Qt::Key_PageUp}, [this] { moveGroupSelection(-1); });
    addShortcutAction(navigateMenu, tr("First Group"), {Qt::Key_Home}, [this] { selectGroup(0); });
    addShortcutAction(navigateMenu, tr("Last Group"), {Qt::Key_End}, [this] { selectGroup(m_groupListModel->rowCount() - 1); });
    navigateMenu->addSeparator();
    addShortcutAction(navigateMenu, tr("Next Photo"), {Qt::Key_Right}, [this] { m_groupView->selectNextPhoto(); });
    addShortcutAction(navigateMenu, tr("Previous Photo"), {Qt::Key_Left}, [this] { m_groupView->selectPreviousPhoto(); });

    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    addShortcutAction(viewMenu, tr("Single Photo / Grid"), {Qt::Key_F}, [this] { m_groupView->toggleSingleMode(); });
    addShortcutAction(viewMenu, tr("Actual Size / Fit"), {Qt::Key_Z}, [this] { m_groupView->toggleActualSize(); });
    addShortcutAction(viewMenu, tr("Fit"), {Qt::Key_Escape}, [this] { m_groupView->resetZoom(); });
}

void MainWindow::addShortcutAction(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                                   const std::function<void()>& handler)
{
    QAction* action = menu->addAction(text);
    action->setShortcuts(shortcuts);
    connect(action, &QAction::triggered, this, handler);
}

void MainWindow::chooseFolder()
{
    const QString lastFolder = QSettings().value("lastFolder").toString();
    const QString folderPath = QFileDialog::getExistingDirectory(this, tr("Open Folder"), lastFolder);
    if (!folderPath.isEmpty())
        openFolder(folderPath);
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
    callbacks.progressChanged = [this](qsizetype processedPhotos, qsizetype totalPhotos) {
        QMetaObject::invokeMethod(
            this, [this, processedPhotos, totalPhotos] { showProgress(processedPhotos, totalPhotos); },
            Qt::QueuedConnection);
    };
    return callbacks;
}

void MainWindow::showPhotos(const QList<PhotoRecord>& photos)
{
    m_analysis.photos = photos;
    m_analysis.groups.clear();
    m_coverThumbnails->setPhotos(m_analysis.photos);
    m_images->setPhotos(m_analysis.photos);
    m_groupListModel->setPhotos(&m_analysis.photos);
    m_groupView->setPhotos(&m_analysis.photos);
    m_statusLabel->setText(tr("%1 photos · comparing…").arg(photos.size()));
    m_photoLabel->clear();
    m_progressBar->setValue(0);
    m_progressBar->setVisible(true);
}

void MainWindow::appendGroups(const QList<PhotoGroup>& groups)
{
    const bool isFirstBatch = m_groupListModel->rowCount() == 0;
    m_groupListModel->appendGroups(groups);
    if (isFirstBatch)
        selectGroup(0);
}

void MainWindow::showProgress(qsizetype processedPhotos, qsizetype totalPhotos)
{
    m_progressBar->setRange(0, static_cast<int>(totalPhotos));
    m_progressBar->setValue(static_cast<int>(processedPhotos));
}

void MainWindow::finishAnalysis()
{
    m_analysis = m_analysisWatcher.result();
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

void MainWindow::selectGroup(int row)
{
    if (row >= 0 && row < m_groupListModel->rowCount())
        m_groupList->setCurrentIndex(m_groupListModel->index(row));
}

void MainWindow::moveGroupSelection(int offset)
{
    selectGroup(m_groupList->currentIndex().row() + offset);
}

void MainWindow::showGroup(const QModelIndex& current)
{
    const int row = current.isValid() ? current.row() : -1;
    m_images->cancelPendingRequests();
    m_groupView->setGroup(m_groupListModel->group(row));
    m_groupList->scrollTo(current);
    prefetchNeighborGroups(row);
}

void MainWindow::prefetchNeighborGroups(int row)
{
    for (const int offset : {1, 2, -1}) {
        const PhotoGroup group = m_groupListModel->group(row + offset);
        const ImageLevel level = m_groupView->levelForGroupSize(group.photoIndexes.size());
        for (const qsizetype photoIndex : group.photoIndexes)
            m_images->request(photoIndex, ImageLevel::Thumbnail, RequestPriority::Prefetch);
        for (const qsizetype photoIndex : group.photoIndexes)
            m_images->request(photoIndex, level, RequestPriority::Prefetch);
    }
}

void MainWindow::showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count)
{
    const PhotoRecord& photo = m_analysis.photos[photoIndex];
    m_photoLabel->setText(QString("%1/%2 · %3 · %4")
                              .arg(position + 1)
                              .arg(count)
                              .arg(QFileInfo(photo.file.path).fileName(), describeExposure(photo.metadata)));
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
