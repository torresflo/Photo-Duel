#pragma once

#include "culling/Decision.h"
#include "analysis/FolderAnalyzer.h"
#include "models/GroupFilterModel.h"
#include "grouping/GroupingParameters.h"
#include "trash/TrashOperation.h"
#include "trash/TrashPlan.h"

#include <QFutureWatcher>
#include <QHash>
#include <QMainWindow>

#include <atomic>

class CullingSession;
class GroupListModel;
class GroupView;
class PhotoImageCache;
class QComboBox;
class QLabel;
class QListView;
class QProgressBar;
class QSplitter;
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

private:
    static constexpr qint64 imageCacheBytes = 2048LL * 1024 * 1024;
    static constexpr int numberedPhotoCount = 9;

    ThumbnailCache* m_coverThumbnails = nullptr;
    PhotoImageCache* m_images = nullptr;
    CullingSession* m_session = nullptr;
    QUndoStack* m_undoStack = nullptr;
    GroupListModel* m_groupListModel = nullptr;
    GroupFilterModel* m_groupFilter = nullptr;
    QComboBox* m_filterBox = nullptr;
    QSplitter* m_splitter = nullptr;
    QListView* m_groupList = nullptr;
    GroupView* m_groupView = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_photoLabel = nullptr;
    QLabel* m_decisionLabel = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QFutureWatcher<FolderAnalysis> m_analysisWatcher;
    std::atomic_bool m_stopRequested = false;
    FolderAnalysis m_analysis;
    qint64 m_analysisStartMilliseconds = 0;
    GroupingParameters m_parameters;
    std::optional<qsizetype> m_pendingFocusPhoto;

    void createViews();
    QWidget* createGroupPanel();
    void createStatusBar();
    void createMenus();
    void createEditMenu();
    void createDecideMenu();
    void createNavigateMenu();
    void createViewMenu();
    void addShortcutAction(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                           const std::function<void()>& handler);

    void restoreSettings();
    void saveGroupingParameters() const;
    void chooseFolder();
    void showGroupingSettings();
    void showKeyboardShortcuts();
    void startAnalysis(const std::function<FolderAnalysis(const AnalysisCallbacks&)>& analysis);
    void stopAnalysis();
    void regroup(const GroupingParameters& parameters);
    void revealPendingFocus();
    bool revealPhoto(qsizetype photoIndex);
    void selectGroupNearPhoto(qsizetype photoIndex);
    AnalysisCallbacks createAnalysisCallbacks();
    void showPhotos(const QList<PhotoRecord>& photos);
    void appendGroups(const QList<PhotoGroup>& groups);
    void applySharpness(const QHash<qsizetype, double>& sharpnessByPhoto);
    void showProgress(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos);
    void finishAnalysis();

    PhotoGroup groupAtRow(int row) const;
    int currentRow() const;
    void selectGroup(int row);
    void moveGroupSelection(int offset);
    void selectNextGroupToDo();
    void advanceToNextGroup();
    int nextGroupToDoRow() const;
    void showGroup(const QModelIndex& current);
    void prefetchNeighborGroups(int row);
    void setGroupFilter(GroupFilterModel::Filter filter);
    void selectClosestGroup(int sourceRow);

    void decideCurrentPhoto(Decision decision);
    void cycleCurrentDecision();
    void keepOnlyPhoto(qsizetype position);
    void keepSuggestedPhoto();
    void decideUndecidedPhotos(Decision decision);
    void applyDecisions(const QHash<qsizetype, Decision>& decisions, const QString& text);
    void revealCommand(int commandIndex);

    void moveRejectedPhotosToTrash();
    bool confirmTrash(const TrashPlan& plan);
    TrashReport runTrash(const TrashPlan& plan);
    void reportTrash(const TrashReport& report);
    QString fileName(qsizetype photoIndex) const;
    static QString countText(qsizetype count, const QString& singular, const QString& plural);

    void showPhotoInformation(qsizetype photoIndex, qsizetype position, qsizetype count);
    void updateDecisionSummary();
    QString describeExposure(const PhotoMetadata& metadata) const;
};
