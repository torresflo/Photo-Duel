#pragma once

#include "GroupingParameters.h"
#include "PhotoGrouper.h"
#include "PhotoRecord.h"

#include <QHash>

#include <functional>

struct FolderAnalysis
{
    QString folderPath;
    QList<PhotoRecord> photos;
    QList<PhotoGroup> groups;
};

struct AnalysisCallbacks
{
    std::function<void(const QList<PhotoRecord>& photos)> photosRead;
    std::function<void(const QList<PhotoGroup>& groups)> groupsFound;
    std::function<void(qsizetype processedPhotos, qsizetype totalPhotos)> progressChanged;
};

class FolderAnalyzer
{
public:
    explicit FolderAnalyzer(const GroupingParameters& parameters = {});

    FolderAnalysis analyze(const QString& folderPath, const AnalysisCallbacks& callbacks = {}) const;

private:
    static constexpr qsizetype photosPerBatch = 64;

    GroupingParameters m_parameters;

    QList<PhotoRecord> readPhotos(const QList<PhotoFile>& files, const QHash<QString, PhotoRecord>& cached) const;
    std::optional<PhotoRecord> findUnchanged(const PhotoFile& file, const QHash<QString, PhotoRecord>& cached) const;
    QList<PhotoGroup> refineGroups(QList<PhotoRecord>& photos, const QList<PhotoGroup>& candidates,
                                   const QList<QList<qsizetype>>& exactDuplicates,
                                   const AnalysisCallbacks& callbacks) const;
    void computeMissingHashes(QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes) const;
    std::optional<quint64> computeHash(const PhotoRecord& photo) const;
    bool isCacheCurrent(const QList<PhotoRecord>& photos, const QHash<QString, PhotoRecord>& cached) const;
};
