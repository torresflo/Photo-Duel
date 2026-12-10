#include "analysis/FolderScanner.h"

#include <QDir>

QList<PhotoFile> FolderScanner::listPhotos(const QString& folderPath) const
{
    const QStringList nameFilters{"*.jpg", "*.jpeg", "*.png"};
    const QFileInfoList entries = QDir(folderPath).entryInfoList(nameFilters, QDir::Files, QDir::Name | QDir::IgnoreCase);

    QList<PhotoFile> photos;
    photos.reserve(entries.size());
    for (const QFileInfo& entry : entries)
        photos.append(PhotoFile{entry.absoluteFilePath(), entry.size(), entry.lastModified()});
    return photos;
}
