#include "MainWindow.h"

#include "GroupListModel.h"
#include "GroupPhotosModel.h"
#include "ThumbnailCache.h"

#include <QDateTime>
#include <QFileDialog>
#include <QLabel>
#include <QListView>
#include <QMenuBar>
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
    connect(&m_analysisWatcher, &QFutureWatcher<FolderAnalysis>::finished, this, &MainWindow::showAnalysis);
}

void MainWindow::openFolder(const QString& folderPath)
{
    if (m_analysisWatcher.isRunning())
        return;
    QSettings().setValue("lastFolder", folderPath);
    setWindowTitle(QString("Photo-Duel — %1").arg(folderPath));
    m_statusLabel->setText(tr("Scanning %1…").arg(folderPath));
    m_analysisStartMilliseconds = QDateTime::currentMSecsSinceEpoch();
    m_analysisWatcher.setFuture(QtConcurrent::run([folderPath] { return FolderAnalyzer().analyze(folderPath); }));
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
    statusBar()->addWidget(m_statusLabel, 1);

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

void MainWindow::showAnalysis()
{
    m_groupListModel->setAnalysis(nullptr);
    m_groupPhotosModel->setAnalysis(nullptr);
    m_analysis = m_analysisWatcher.result();
    m_coverThumbnails->setPhotos(m_analysis.photos);
    m_gridThumbnails->setPhotos(m_analysis.photos);
    m_groupListModel->setAnalysis(&m_analysis);
    m_groupPhotosModel->setAnalysis(&m_analysis);

    qsizetype groupedPhotos = 0;
    for (const PhotoGroup& group : std::as_const(m_analysis.groups))
        groupedPhotos += group.photoIndexes.size();
    const double elapsedSeconds = (QDateTime::currentMSecsSinceEpoch() - m_analysisStartMilliseconds) / 1000.0;
    m_statusLabel->setText(tr("%1 photos · %2 groups (%3 photos) · scanned in %4 s")
                               .arg(m_analysis.photos.size())
                               .arg(m_analysis.groups.size())
                               .arg(groupedPhotos)
                               .arg(elapsedSeconds, 0, 'f', 1));

    if (m_groupListModel->rowCount() > 0)
        m_groupList->setCurrentIndex(m_groupListModel->index(0));
    m_groupList->setFocus();
}

void MainWindow::showGroup(const QModelIndex& current)
{
    m_groupPhotosModel->setGroup(current.isValid() ? current.row() : -1);
}
