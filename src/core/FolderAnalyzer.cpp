#include "FolderAnalyzer.h"

#include "ExactDuplicateFinder.h"
#include "FolderScanner.h"
#include "PhotoMetadataReader.h"

#include <QtConcurrent>

FolderAnalyzer::FolderAnalyzer(const GroupingParameters& parameters)
    : m_parameters(parameters)
{
}

FolderAnalysis FolderAnalyzer::analyze(const QString& folderPath) const
{
    FolderAnalysis analysis;
    analysis.folderPath = folderPath;
    analysis.photos = readPhotos(folderPath);
    const QList<QList<qsizetype>> exactDuplicates = ExactDuplicateFinder().find(analysis.photos);
    analysis.groups = PhotoGrouper(m_parameters).group(analysis.photos, exactDuplicates);
    return analysis;
}

QList<PhotoRecord> FolderAnalyzer::readPhotos(const QString& folderPath) const
{
    const QList<PhotoFile> files = FolderScanner().listPhotos(folderPath);
    return QtConcurrent::blockingMapped(files, [](const PhotoFile& file) {
        return PhotoRecord{file, PhotoMetadataReader().read(file.path)};
    });
}
