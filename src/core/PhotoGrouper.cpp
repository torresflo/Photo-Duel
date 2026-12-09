#include "PhotoGrouper.h"

#include "DisjointSet.h"
#include "GeoDistance.h"
#include "PerceptualHasher.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <numeric>

PhotoGrouper::PhotoGrouper(const GroupingParameters& parameters)
    : m_parameters(parameters)
{
}

QList<PhotoGroup> PhotoGrouper::group(const QList<PhotoRecord>& photos,
                                      const QList<QList<qsizetype>>& exactDuplicates) const
{
    QList<qsizetype> allIndexes(photos.size());
    std::iota(allIndexes.begin(), allIndexes.end(), 0);
    return group(photos, allIndexes, exactDuplicates);
}

QList<PhotoGroup> PhotoGrouper::group(const QList<PhotoRecord>& photos, const QList<qsizetype>& photoIndexes,
                                      const QList<QList<qsizetype>>& exactDuplicates) const
{
    const QList<qsizetype> order = chronologicalOrder(photos, photoIndexes);
    DisjointSet components(photos.size());
    for (qsizetype position = 1; position < order.size(); ++position) {
        if (areLinked(photos[order[position - 1]], photos[order[position]]))
            components.unite(order[position - 1], order[position]);
    }
    uniteExactDuplicates(components, photoIndexes, exactDuplicates);
    return collectGroups(components, order);
}

QList<qsizetype> PhotoGrouper::chronologicalOrder(const QList<PhotoRecord>& photos,
                                                  QList<qsizetype> photoIndexes) const
{
    std::stable_sort(photoIndexes.begin(), photoIndexes.end(), [&](qsizetype first, qsizetype second) {
        return photos[first].timestampMilliseconds() < photos[second].timestampMilliseconds();
    });
    return photoIndexes;
}

bool PhotoGrouper::areLinked(const PhotoRecord& previous, const PhotoRecord& next) const
{
    const qint64 gap = next.timestampMilliseconds() - previous.timestampMilliseconds();
    if (gap > m_parameters.maximumTimeGapMilliseconds)
        return false;

    const auto& previousPosition = previous.metadata.position;
    const auto& nextPosition = next.metadata.position;
    if (previousPosition && nextPosition
        && GeoDistance::metersBetween(*previousPosition, *nextPosition) > m_parameters.maximumDistanceMeters)
        return false;
    return areVisuallySimilar(previous, next);
}

bool PhotoGrouper::areVisuallySimilar(const PhotoRecord& previous, const PhotoRecord& next) const
{
    if (!previous.perceptualHash || !next.perceptualHash)
        return true;
    return PerceptualHasher::distance(*previous.perceptualHash, *next.perceptualHash)
        <= m_parameters.maximumHashDistance;
}

void PhotoGrouper::uniteExactDuplicates(DisjointSet& components, const QList<qsizetype>& photoIndexes,
                                        const QList<QList<qsizetype>>& exactDuplicates) const
{
    const QSet<qsizetype> selected(photoIndexes.cbegin(), photoIndexes.cend());
    for (const QList<qsizetype>& duplicates : exactDuplicates) {
        for (const qsizetype index : duplicates) {
            if (selected.contains(duplicates.first()) && selected.contains(index))
                components.unite(duplicates.first(), index);
        }
    }
}

QList<PhotoGroup> PhotoGrouper::collectGroups(DisjointSet& components, const QList<qsizetype>& order) const
{
    QList<PhotoGroup> groups;
    QHash<qsizetype, qsizetype> groupIndexByRoot;
    for (const qsizetype index : order) {
        const qsizetype root = components.find(index);
        if (!groupIndexByRoot.contains(root)) {
            groupIndexByRoot.insert(root, groups.size());
            groups.append(PhotoGroup{});
        }
        groups[groupIndexByRoot.value(root)].photoIndexes.append(index);
    }
    groups.removeIf([](const PhotoGroup& group) { return group.photoIndexes.size() < 2; });
    return groups;
}
