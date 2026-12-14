#pragma once

#include "analysis/FolderAnalyzer.h"
#include "faces/FaceParameters.h"
#include "grouping/GroupingParameters.h"
#include "theme/Theme.h"
#include "views/ComparisonView.h"

#include <QHash>
#include <QMainWindow>

#include <memory>

class AnalysisRunner;
class CullingSession;
class DecisionController;
class MainWindowUi;
class PhotoImageCache;
class QUndoStack;
class ThumbnailCache;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void openFolder(const QString& folderPath);

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    static constexpr qint64 imageCacheBytes = 2048LL * 1024 * 1024;

    Theme* m_theme = nullptr;
    ThumbnailCache* m_coverThumbnails = nullptr;
    PhotoImageCache* m_images = nullptr;
    CullingSession* m_session = nullptr;
    AnalysisRunner* m_analysisRunner = nullptr;
    QUndoStack* m_undoStack = nullptr;
    std::unique_ptr<MainWindowUi> m_ui;
    DecisionController* m_decisionController = nullptr;
    FolderAnalysis m_analysis;
    GroupingParameters m_parameters;
    FaceParameters m_faceParameters;
    std::optional<qsizetype> m_pendingFocusPhoto;

    void connectFileActions();
    void connectEditActions();
    void connectDecideActions();
    void connectNavigateActions();
    void connectViewActions();
    void connectHelpActions();
    void connectViews();
    void connectServices();
    void updateActionAvailability();
    static void setActionsEnabled(const QList<QAction*>& actions, bool enabled);

    void restoreSettings();
    void setThemeMode(Theme::Mode mode);
    void setHintBarVisible(bool visible);
    void setFullScreen(bool fullScreen);
    void fitOrExitFullScreen();
    void showWelcome();
    void reopenLastFolder();
    void chooseFolder();
    QString droppedFolder(const QDropEvent& event) const;
    void showCurrentPhotoInFileManager();
    void showGroupingSettings();
    void showFaceSettings();
    void showKeyboardShortcuts();
    void showAbout();
    void stopAnalysis();
    void regroup(const GroupingParameters& parameters);
    void setFaceParameters(const FaceParameters& parameters);
    void zoomToNextFace();
    void revealPendingFocus();
    bool revealPhoto(qsizetype photoIndex);
    void selectGroupNearPhoto(qsizetype photoIndex);
    void showPhotos(const QList<PhotoRecord>& photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void applyScores(const QHash<qsizetype, PhotoScores>& scoresByPhoto);
    void showProgress(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos);
    void finishAnalysis(const FolderAnalysis& analysis, qint64 elapsedMilliseconds);

    void showGroup(int row);
    void prefetchNeighborGroups(int row);
    void showViewMode(ViewMode mode);

    void moveRejectedPhotosToTrash();

    void showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count);
    void updateDecisionSummary();
    void updateEmptyState();
    void showEmptyState();
    void showAllGroupsDoneState();
};
