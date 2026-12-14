#pragma once

#include "grouping/GroupingParameters.h"
#include "grouping/PhotoGrouper.h"
#include "analysis/PhotoRecord.h"

#include <QHash>

#include <functional>

class AnalysisCache;
class FaceAnalyzer;

struct FolderAnalysis
{
    QString folderPath;
    QList<PhotoRecord> photos;
    QList<QList<qsizetype>> exactDuplicates;
    QList<PhotoGroup> groups;
};

struct PhotoScores
{
    double sharpness = 0.0;
    std::optional<FaceAnalysis> faces;
};

enum class AnalysisStep
{
    Grouping,
    ScoringSharpness,
};

struct AnalysisCallbacks
{
    std::function<void(const QList<PhotoRecord>& photos)> photosRead;
    std::function<void(const QList<PhotoGroup>& groups)> groupsFound;
    std::function<void(const QHash<qsizetype, PhotoScores>& scoresByPhoto)> photosScored;
    std::function<void(AnalysisStep step, qsizetype processedPhotos, qsizetype totalPhotos)> progressChanged;
    std::function<bool()> isStopRequested;
};

class FolderAnalyzer
{
public:
    explicit FolderAnalyzer(const GroupingParameters& parameters = {}, bool analyzesFaces = true);

    FolderAnalysis analyze(const QString& folderPath, const AnalysisCallbacks& callbacks = {}) const;
    FolderAnalysis regroup(FolderAnalysis analysis, const AnalysisCallbacks& callbacks = {}) const;

private:
    static constexpr qsizetype photosPerBatch = 64;

    GroupingParameters m_parameters;
    bool m_analyzesFaces = true;

    void groupAndScore(FolderAnalysis& analysis, const AnalysisCallbacks& callbacks,
                       const std::function<void()>& storeProgress) const;
    QList<PhotoRecord> readPhotos(const QList<PhotoFile>& files, const QHash<QString, PhotoRecord>& cached) const;
    std::optional<PhotoRecord> findUnchanged(const PhotoFile& file, const QHash<QString, PhotoRecord>& cached) const;
    QList<PhotoGroup> refineGroups(QList<PhotoRecord>& photos, const QList<PhotoGroup>& candidates,
                                   const QList<QList<qsizetype>>& exactDuplicates,
                                   const AnalysisCallbacks& callbacks) const;
    void computeMissingSignatures(QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes) const;
    PhotoRecord withVisualSignatures(PhotoRecord photo) const;
    void scorePhotos(QList<PhotoRecord>& photos, const QList<PhotoGroup>& groups, const AnalysisCallbacks& callbacks) const;
    QHash<qsizetype, PhotoScores> computeMissingScores(QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                                       const FaceAnalyzer* faceAnalyzer) const;
    std::optional<PhotoScores> computeScores(const PhotoRecord& photo, const FaceAnalyzer* faceAnalyzer) const;
    bool isStopRequested(const AnalysisCallbacks& callbacks) const;
    void storeIfChanged(AnalysisCache& cache, const QList<PhotoRecord>& photos,
                        const QHash<QString, PhotoRecord>& cached) const;
    static qsizetype computedValueCount(const QList<PhotoRecord>& photos);
    bool isCacheCurrent(const QList<PhotoRecord>& photos, const QHash<QString, PhotoRecord>& cached) const;
};
