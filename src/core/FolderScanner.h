#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

struct PhotoFile
{
    QString path;
    qint64 size = 0;
    QDateTime lastModified;
};

class FolderScanner
{
public:
    QList<PhotoFile> listPhotos(const QString& folderPath) const;
};
