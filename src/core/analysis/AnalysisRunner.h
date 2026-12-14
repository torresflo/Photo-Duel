#pragma once

#include "analysis/FolderAnalyzer.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>

#include <atomic>
#include <functional>
#include <optional>

class AnalysisRunner : public QObject
{
    Q_OBJECT

public:
    explicit AnalysisRunner(QObject* parent = nullptr);
    ~AnalysisRunner() override;

    void analyze(const QString& folderPath, const GroupingParameters& parameters, bool analyzesFaces);
    void regroup(const FolderAnalysis& analysis, const GroupingParameters& parameters, bool analyzesFaces);
    std::optional<FolderAnalysis> stop();
    bool isRunning() const;

signals:
    void photosRead(const QList<PhotoRecord>& photos);
    void groupsFound(const QList<PhotoGroup>& groups);
    void photosScored(const QHash<qsizetype, PhotoScores>& scoresByPhoto);
    void progressChanged(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos);
    void finished(const FolderAnalysis& analysis, qint64 elapsedMilliseconds);

private:
    QFutureWatcher<FolderAnalysis> m_watcher;
    std::atomic_bool m_stopRequested = false;
    QElapsedTimer m_elapsedTimer;

    void start(const std::function<FolderAnalysis(const AnalysisCallbacks&)>& analysis);
    void waitForStop();
    AnalysisCallbacks createCallbacks();
    void emitFinished();
};
