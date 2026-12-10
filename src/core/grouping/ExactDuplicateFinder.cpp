#include "grouping/ExactDuplicateFinder.h"

#include <QCryptographicHash>
#include <QFile>
#include <QHash>

QList<QList<qsizetype>> ExactDuplicateFinder::find(const QList<PhotoRecord>& photos) const
{
    QHash<qint64, QList<qsizetype>> indexesBySize;
    for (qsizetype index = 0; index < photos.size(); ++index)
        indexesBySize[photos[index].file.size].append(index);

    QList<QList<qsizetype>> duplicates;
    for (const QList<qsizetype>& sameSize : std::as_const(indexesBySize)) {
        if (sameSize.size() > 1)
            duplicates.append(splitByContent(photos, sameSize));
    }
    return duplicates;
}

QList<QList<qsizetype>> ExactDuplicateFinder::splitByContent(const QList<PhotoRecord>& photos,
                                                             const QList<qsizetype>& sameSize) const
{
    QHash<QByteArray, QList<qsizetype>> indexesByHash;
    for (const qsizetype index : sameSize) {
        const QByteArray hash = contentHash(photos[index].file.path);
        if (!hash.isEmpty())
            indexesByHash[hash].append(index);
    }

    QList<QList<qsizetype>> duplicates;
    for (const QList<qsizetype>& sameContent : std::as_const(indexesByHash)) {
        if (sameContent.size() > 1)
            duplicates.append(sameContent);
    }
    return duplicates;
}

QByteArray ExactDuplicateFinder::contentHash(const QString& filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(&file);
    return hash.result();
}
