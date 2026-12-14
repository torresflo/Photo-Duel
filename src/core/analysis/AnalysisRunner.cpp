#include "analysis/AnalysisRunner.h"

#include <QCoreApplication>
#include <QtConcurrent>

AnalysisRunner::AnalysisRunner(QObject* parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFutureWatcher<FolderAnalysis>::finished, this, &AnalysisRunner::emitFinished);
}

AnalysisRunner::~AnalysisRunner()
{
    m_stopRequested = true;
    m_watcher.waitForFinished();
}

void AnalysisRunner::analyze(const QString& folderPath, const GroupingParameters& parameters, bool analyzesFaces)
{
    start([folderPath, parameters, analyzesFaces](const AnalysisCallbacks& callbacks) {
        return FolderAnalyzer(parameters, analyzesFaces).analyze(folderPath, callbacks);
    });
}

void AnalysisRunner::regroup(const FolderAnalysis& analysis, const GroupingParameters& parameters, bool analyzesFaces)
{
    start([analysis, parameters, analyzesFaces](const AnalysisCallbacks& callbacks) {
        return FolderAnalyzer(parameters, analyzesFaces).regroup(analysis, callbacks);
    });
}

std::optional<FolderAnalysis> AnalysisRunner::stop()
{
    waitForStop();
    const QFuture<FolderAnalysis> future = m_watcher.future();
    if (!future.isValid())
        return std::nullopt;
    return future.result();
}

bool AnalysisRunner::isRunning() const
{
    return m_watcher.isRunning();
}

void AnalysisRunner::start(const std::function<FolderAnalysis(const AnalysisCallbacks&)>& analysis)
{
    waitForStop();
    m_stopRequested = false;
    m_elapsedTimer.start();
    const AnalysisCallbacks callbacks = createCallbacks();
    // Replacing the future drops the finished signal of a stopped analysis.
    m_watcher.setFuture(QtConcurrent::run([analysis, callbacks] { return analysis(callbacks); }));
}

void AnalysisRunner::waitForStop()
{
    // The analyzer checks the request between two batches, so this waits a fraction of a second at most.
    m_stopRequested = true;
    m_watcher.waitForFinished();
    // Results still queued are delivered now, so none arrives after a new analysis has started.
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
}

AnalysisCallbacks AnalysisRunner::createCallbacks()
{
    // Callbacks run on the analysis thread: each one forwards its data to the runner's thread.
    AnalysisCallbacks callbacks;
    callbacks.photosRead = [this](const QList<PhotoRecord>& photos) {
        QMetaObject::invokeMethod(this, [this, photos] { emit photosRead(photos); }, Qt::QueuedConnection);
    };
    callbacks.groupsFound = [this](const QList<PhotoGroup>& groups) {
        QMetaObject::invokeMethod(this, [this, groups] { emit groupsFound(groups); }, Qt::QueuedConnection);
    };
    callbacks.photosScored = [this](const QHash<qsizetype, PhotoScores>& scoresByPhoto) {
        QMetaObject::invokeMethod(this, [this, scoresByPhoto] { emit photosScored(scoresByPhoto); }, Qt::QueuedConnection);
    };
    callbacks.progressChanged = [this](AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos) {
        QMetaObject::invokeMethod(
            this, [this, step, processedPhotos, totalPhotos] { emit progressChanged(step, processedPhotos, totalPhotos); },
            Qt::QueuedConnection);
    };
    callbacks.isStopRequested = [this] { return m_stopRequested.load(); };
    return callbacks;
}

void AnalysisRunner::emitFinished()
{
    if (m_watcher.isRunning())
        return;
    emit finished(m_watcher.result(), m_elapsedTimer.elapsed());
}
