#pragma once

#include "FolderAnalyzer.h"

#include <QFutureWatcher>
#include <QMainWindow>

class GroupListModel;
class GroupPhotosModel;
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
    ThumbnailCache* m_coverThumbnails = nullptr;
    ThumbnailCache* m_gridThumbnails = nullptr;
    GroupListModel* m_groupListModel = nullptr;
    GroupPhotosModel* m_groupPhotosModel = nullptr;
    QListView* m_groupList = nullptr;
    QListView* m_photoGrid = nullptr;
    QLabel* m_statusLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QFutureWatcher<FolderAnalysis> m_analysisWatcher;
    FolderAnalysis m_analysis;
    qint64 m_analysisStartMilliseconds = 0;

    void createViews();
    void createMenus();
    void chooseFolder();
    AnalysisCallbacks createAnalysisCallbacks();
    void showPhotos(const QList<PhotoRecord>& photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void showProgress(qsizetype processedPhotos, qsizetype totalPhotos);
    void finishAnalysis();
    void showGroup(const QModelIndex& current);
};
