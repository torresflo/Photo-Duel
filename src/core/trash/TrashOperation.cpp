#include "trash/TrashOperation.h"

TrashOperation::TrashOperation(MoveFunction moveFile)
    : m_moveFile(std::move(moveFile))
{
}

TrashReport TrashOperation::run(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                const ProgressFunction& continueAfterProgress) const
{
    TrashReport report;
    for (qsizetype processed = 0; processed < photoIndexes.size(); ++processed) {
        if (continueAfterProgress && !continueAfterProgress(processed, photoIndexes.size())) {
            report.stopped = true;
            return report;
        }
        const qsizetype photoIndex = photoIndexes[processed];
        const PhotoFile& file = photos[photoIndex].file;
        if (const std::optional<QString> error = m_moveFile(file.path)) {
            report.failures.append(TrashFailure{photoIndex, *error});
            continue;
        }
        report.movedPhotoIndexes.append(photoIndex);
        report.movedBytes += file.size;
    }
    if (continueAfterProgress)
        continueAfterProgress(photoIndexes.size(), photoIndexes.size());
    return report;
}
