#include "MainWindow.h"

#include "GroupListModel.h"
#include "GroupPhotosModel.h"
#include "ThumbnailCache.h"

#include <QDateTime>
#include <QFileDialog>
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

    m_coverThumbnails = new ThumbnailCache(QSize(128, 128), ThumbnailLoader::Source::PreferEmbedded, 64 * 1024 * 1024, this);
    m_gridThumbnails = new ThumbnailCache(GroupPhotosModel::thumbnailSize, ThumbnailLoader::Source::PreferEmbedded, 256 * 1024 * 1024, this);
    m_groupListModel = new GroupListModel(*m_coverThumbnails, this);
    m_groupPhotosModel = new GroupPhotosModel(*m_gridThumbnails, this);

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

    m_photoGrid = new QListView;
    m_photoGrid->setModel(m_groupPhotosModel);
    m_photoGrid->setViewMode(QListView::IconMode);
    m_photoGrid->setIconSize(GroupPhotosModel::thumbnailSize);
    m_photoGrid->setGridSize(GroupPhotosModel::itemSize + QSize(10, 10));
    m_photoGrid->setResizeMode(QListView::Adjust);
    m_photoGrid->setMovement(QListView::Static);
    m_photoGrid->setUniformItemSizes(true);
    m_photoGrid->setWordWrap(true);

    auto* splitter = new QSplitter;
    splitter->addWidget(m_groupList);
    splitter->addWidget(m_photoGrid);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({320, 1080});
    setCentralWidget(splitter);

    m_statusLabel = new QLabel(tr("Open a folder to start (Ctrl+O)"));
    m_progressBar = new QProgressBar;
    m_progressBar->setMaximumWidth(240);
    m_progressBar->setVisible(false);
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addPermanentWidget(m_progressBar);

    connect(m_groupList->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::showGroup);
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(tr("&Open Folder…"), QKeySequence::Open, this, &MainWindow::chooseFolder);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);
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
    m_gridThumbnails->setPhotos(m_analysis.photos);
    m_groupListModel->setPhotos(&m_analysis.photos);
    m_groupPhotosModel->setPhotos(&m_analysis.photos);
    m_statusLabel->setText(tr("%1 photos · comparing…").arg(photos.size()));
    m_progressBar->setValue(0);
    m_progressBar->setVisible(true);
}

void MainWindow::appendGroups(const QList<PhotoGroup>& groups)
{
    const bool isFirstBatch = m_groupListModel->rowCount() == 0;
    m_groupListModel->appendGroups(groups);
    if (isFirstBatch && m_groupListModel->rowCount() > 0) {
        m_groupList->setCurrentIndex(m_groupListModel->index(0));
        m_groupList->setFocus();
    }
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

void MainWindow::showGroup(const QModelIndex& current)
{
    m_groupPhotosModel->setGroup(m_groupListModel->group(current.isValid() ? current.row() : -1));
}
