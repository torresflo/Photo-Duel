#pragma once

#include "GroupingParameters.h"
#include "PhotoRecord.h"

#include <QList>

struct PhotoGroup
{
    QList<qsizetype> photoIndexes;
};

class DisjointSet;

class PhotoGrouper
{
public:
    explicit PhotoGrouper(const GroupingParameters& parameters);

    QList<PhotoGroup> group(const QList<PhotoRecord>& photos, const QList<QList<qsizetype>>& exactDuplicates) const;

private:
    GroupingParameters m_parameters;

    QList<qsizetype> chronologicalOrder(const QList<PhotoRecord>& photos) const;
    bool areLinked(const PhotoRecord& previous, const PhotoRecord& next) const;
    QList<PhotoGroup> collectGroups(DisjointSet& components, const QList<qsizetype>& order) const;
};
