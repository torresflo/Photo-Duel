#include "analysis/FolderAnalyzer.h"

#include "analysis/AnalysisCache.h"
#include "faces/FaceAnalyzer.h"
#include "grouping/ExactDuplicateFinder.h"
#include "analysis/FolderScanner.h"
#include "imaging/PerceptualHasher.h"
#include "metadata/PhotoMetadataReader.h"
#include "loading/PhotoImageLoader.h"
#include "imaging/SharpnessEstimator.h"

#include <QFileInfo>
#include <QtConcurrent>

FolderAnalyzer::FolderAnalyzer(const GroupingParameters& parameters, bool analyzesFaces)
    : m_parameters(parameters)
    , m_analyzesFaces(analyzesFaces)
{
}

FolderAnalysis FolderAnalyzer::analyze(const QString& folderPath, const AnalysisCallbacks& callbacks) const
{
    AnalysisCache cache(folderPath);
    const QHash<QString, PhotoRecord> cached = cache.load(folderPath);

    FolderAnalysis analysis;
    analysis.folderPath = folderPath;
    analysis.photos = readPhotos(FolderScanner().listPhotos(folderPath), cached);
    if (callbacks.photosRead)
        callbacks.photosRead(analysis.photos);

    analysis.exactDuplicates = ExactDuplicateFinder().find(analysis.photos);
    groupAndScore(analysis, callbacks, [&] { storeIfChanged(cache, analysis.photos, cached); });
    return analysis;
}

FolderAnalysis FolderAnalyzer::regroup(FolderAnalysis analysis, const AnalysisCallbacks& callbacks) const
{
    // The photo list is reused as is: only hashes and scores of newly grouped photos are computed.
    AnalysisCache cache(analysis.folderPath);
    qsizetype storedValueCount = computedValueCount(analysis.photos);
    groupAndScore(analysis, callbacks, [&] {
        const qsizetype valueCount = computedValueCount(analysis.photos);
        if (valueCount != storedValueCount)
            cache.store(analysis.photos);
        storedValueCount = valueCount;
    });
    return analysis;
}

void FolderAnalyzer::groupAndScore(FolderAnalysis& analysis, const AnalysisCallbacks& callbacks,
                                   const std::function<void()>& storeProgress) const
{
    const QList<PhotoGroup> candidates = PhotoGrouper(m_parameters).group(analysis.photos, analysis.exactDuplicates);
    analysis.groups = refineGroups(analysis.photos, candidates, analysis.exactDuplicates, callbacks);
    storeProgress();
    if (isStopRequested(callbacks))
        return;
    scorePhotos(analysis.photos, analysis.groups, callbacks);
    storeProgress();
}

QList<PhotoRecord> FolderAnalyzer::readPhotos(const QList<PhotoFile>& files,
                                              const QHash<QString, PhotoRecord>& cached) const
{
    return QtConcurrent::blockingMapped(files, [this, &cached](const PhotoFile& file) {
        if (auto unchanged = findUnchanged(file, cached))
            return *unchanged;
        PhotoRecord record;
        record.file = file;
        record.metadata = PhotoMetadataReader().read(file.path);
        return record;
    });
}

std::optional<PhotoRecord> FolderAnalyzer::findUnchanged(const PhotoFile& file,
                                                         const QHash<QString, PhotoRecord>& cached) const
{
    const auto entry = cached.constFind(QFileInfo(file.path).fileName());
    if (entry == cached.cend() || entry->file.size != file.size
        || entry->file.lastModified.toMSecsSinceEpoch() != file.lastModified.toMSecsSinceEpoch())
        return std::nullopt;
    PhotoRecord record = *entry;
    record.file = file;
    return record;
}

QList<PhotoGroup> FolderAnalyzer::refineGroups(QList<PhotoRecord>& photos, const QList<PhotoGroup>& candidates,
                                               const QList<QList<qsizetype>>& exactDuplicates,
                                               const AnalysisCallbacks& callbacks) const
{
    qsizetype totalPhotos = 0;
    for (const PhotoGroup& candidate : candidates)
        totalPhotos += candidate.photoIndexes.size();

    const PhotoGrouper grouper(m_parameters);
    QList<PhotoGroup> groups;
    qsizetype processedPhotos = 0;
    qsizetype batchStart = 0;
    while (batchStart < candidates.size() && !isStopRequested(callbacks)) {
        qsizetype batchEnd = batchStart;
        QList<qsizetype> batchIndexes;
        while (batchEnd < candidates.size() && batchIndexes.size() < photosPerBatch)
            batchIndexes.append(candidates[batchEnd++].photoIndexes);
        computeMissingSignatures(photos, batchIndexes);

        QList<PhotoGroup> batchGroups;
        for (qsizetype candidate = batchStart; candidate < batchEnd; ++candidate)
            batchGroups.append(grouper.group(photos, candidates[candidate].photoIndexes, exactDuplicates));
        groups.append(batchGroups);
        processedPhotos += batchIndexes.size();
        if (callbacks.groupsFound && !batchGroups.isEmpty())
            callbacks.groupsFound(batchGroups);
        if (callbacks.progressChanged)
            callbacks.progressChanged(AnalysisStep::Grouping, processedPhotos, totalPhotos);
        batchStart = batchEnd;
    }
    return groups;
}

void FolderAnalyzer::computeMissingSignatures(QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes) const
{
    QList<qsizetype> missing;
    for (const qsizetype index : photoIndexes) {
        if (!photos[index].perceptualHash || !photos[index].colorHistogram)
            missing.append(index);
    }
    const QList<PhotoRecord> computed = QtConcurrent::blockingMapped(
        missing, [this, &photos](qsizetype index) { return withVisualSignatures(photos[index]); });
    for (qsizetype position = 0; position < missing.size(); ++position)
        photos[missing[position]] = computed[position];
}

PhotoRecord FolderAnalyzer::withVisualSignatures(PhotoRecord photo) const
{
    const QImage image = PhotoImageLoader().load(photo, QSize(64, 64), PhotoImageLoader::Source::PreferEmbedded);
    if (image.isNull())
        return photo;
    photo.perceptualHash = PerceptualHasher().hash(image);
    photo.colorHistogram = ColorHistogram::fromImage(image);
    return photo;
}

void FolderAnalyzer::scorePhotos(QList<PhotoRecord>& photos, const QList<PhotoGroup>& groups,
                                 const AnalysisCallbacks& callbacks) const
{
    QList<qsizetype> groupedPhotos;
    for (const PhotoGroup& group : groups)
        groupedPhotos.append(group.photoIndexes);
    std::optional<FaceAnalyzer> faceAnalyzer;
    if (m_analyzesFaces)
        faceAnalyzer.emplace();
    const FaceAnalyzer* availableFaceAnalyzer = faceAnalyzer && faceAnalyzer->isValid() ? &*faceAnalyzer : nullptr;
    for (qsizetype start = 0; start < groupedPhotos.size() && !isStopRequested(callbacks); start += photosPerBatch) {
        const QHash<qsizetype, PhotoScores> scores
            = computeMissingScores(photos, groupedPhotos.mid(start, photosPerBatch), availableFaceAnalyzer);
        if (callbacks.photosScored && !scores.isEmpty())
            callbacks.photosScored(scores);
        if (callbacks.progressChanged)
            callbacks.progressChanged(AnalysisStep::ScoringSharpness,
                                      std::min(start + photosPerBatch, groupedPhotos.size()), groupedPhotos.size());
    }
}

QHash<qsizetype, PhotoScores> FolderAnalyzer::computeMissingScores(QList<PhotoRecord>& photos,
                                                                  const QList<qsizetype>& photoIndexes,
                                                                  const FaceAnalyzer* faceAnalyzer) const
{
    QList<qsizetype> missing;
    for (const qsizetype index : photoIndexes) {
        if (!photos[index].sharpness || (faceAnalyzer && !photos[index].faces))
            missing.append(index);
    }
    const QList<std::optional<PhotoScores>> scores = QtConcurrent::blockingMapped(
        missing, [this, &photos, faceAnalyzer](qsizetype index) { return computeScores(photos[index], faceAnalyzer); });
    QHash<qsizetype, PhotoScores> computed;
    for (qsizetype position = 0; position < missing.size(); ++position) {
        if (!scores[position])
            continue;
        photos[missing[position]].sharpness = scores[position]->sharpness;
        if (scores[position]->faces)
            photos[missing[position]].faces = scores[position]->faces;
        computed.insert(missing[position], *scores[position]);
    }
    return computed;
}

std::optional<PhotoScores> FolderAnalyzer::computeScores(const PhotoRecord& photo, const FaceAnalyzer* faceAnalyzer) const
{
    const int side = SharpnessEstimator::analyzedLongSide;
    const QImage image = PhotoImageLoader().decodeScaled(photo.file.path, QSize(side, side));
    if (image.isNull())
        return std::nullopt;
    PhotoScores scores;
    scores.sharpness = SharpnessEstimator().score(image);
    if (faceAnalyzer)
        scores.faces = faceAnalyzer->analyze(image, photo.file.path);
    return scores;
}

bool FolderAnalyzer::isStopRequested(const AnalysisCallbacks& callbacks) const
{
    return callbacks.isStopRequested && callbacks.isStopRequested();
}

void FolderAnalyzer::storeIfChanged(AnalysisCache& cache, const QList<PhotoRecord>& photos,
                                    const QHash<QString, PhotoRecord>& cached) const
{
    if (!isCacheCurrent(photos, cached))
        cache.store(photos);
}

qsizetype FolderAnalyzer::computedValueCount(const QList<PhotoRecord>& photos)
{
    return std::count_if(photos.cbegin(), photos.cend(), [](const PhotoRecord& photo) { return photo.perceptualHash.has_value(); })
        + std::count_if(photos.cbegin(), photos.cend(), [](const PhotoRecord& photo) { return photo.colorHistogram.has_value(); })
        + std::count_if(photos.cbegin(), photos.cend(), [](const PhotoRecord& photo) { return photo.sharpness.has_value(); })
        + std::count_if(photos.cbegin(), photos.cend(), [](const PhotoRecord& photo) { return photo.faces.has_value(); });
}

bool FolderAnalyzer::isCacheCurrent(const QList<PhotoRecord>& photos, const QHash<QString, PhotoRecord>& cached) const
{
    if (photos.size() != cached.size())
        return false;
    for (const PhotoRecord& photo : photos) {
        const auto entry = cached.constFind(QFileInfo(photo.file.path).fileName());
        if (entry == cached.cend() || entry->file.size != photo.file.size
            || entry->file.lastModified.toMSecsSinceEpoch() != photo.file.lastModified.toMSecsSinceEpoch()
            || entry->perceptualHash != photo.perceptualHash || entry->colorHistogram != photo.colorHistogram
            || entry->sharpness != photo.sharpness || entry->faces != photo.faces)
            return false;
    }
    return true;
}
