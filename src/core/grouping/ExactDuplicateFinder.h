#pragma once

#include "analysis/PhotoRecord.h"

#include <QList>

class ExactDuplicateFinder
{
public:
    QList<QList<qsizetype>> find(const QList<PhotoRecord>& photos) const;

private:
    QList<QList<qsizetype>> splitByContent(const QList<PhotoRecord>& photos, const QList<qsizetype>& sameSize) const;
    QByteArray contentHash(const QString& filePath) const;
};
