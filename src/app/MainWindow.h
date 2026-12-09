#pragma once

#include "FolderAnalyzer.h"

#include <QFutureWatcher>
#include <QMainWindow>

class GroupListModel;
class GroupView;
class PhotoImageCache;
class QLabel;
class QListView;
class QProgressBar;
class ThumbnailCache;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void openFolder(const QString& folderPath);

private:
    static constexpr qint64 imageCacheBytes = 2048LL * 1024 * 1024;

    ThumbnailCache* m_coverThumbnails = nullptr;
    PhotoImageCache* m_images = nullptr;
    GroupListModel* m_groupListModel = nullptr;
    QListView* m_groupList = nullptr;
    GroupView* m_groupView = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_photoLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QFutureWatcher<FolderAnalysis> m_analysisWatcher;
    FolderAnalysis m_analysis;
    qint64 m_analysisStartMilliseconds = 0;

    void createViews();
    void createMenus();
    void addShortcutAction(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                           const std::function<void()>& handler);
    void chooseFolder();
    AnalysisCallbacks createAnalysisCallbacks();
    void showPhotos(const QList<PhotoRecord>& photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void showProgress(qsizetype processedPhotos, qsizetype totalPhotos);
    void finishAnalysis();
    void selectGroup(int row);
    void moveGroupSelection(int offset);
    void showGroup(const QModelIndex& current);
    void prefetchNeighborGroups(int row);
    void showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count);
    QString describeExposure(const PhotoMetadata& metadata) const;
};
