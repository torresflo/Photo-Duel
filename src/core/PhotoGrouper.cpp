#include "PhotoGrouper.h"

#include "DisjointSet.h"
#include "GeoDistance.h"

#include <QHash>

#include <algorithm>
#include <numeric>

PhotoGrouper::PhotoGrouper(const GroupingParameters& parameters)
    : m_parameters(parameters)
{
}

QList<PhotoGroup> PhotoGrouper::group(const QList<PhotoRecord>& photos,
                                      const QList<QList<qsizetype>>& exactDuplicates) const
{
    const QList<qsizetype> order = chronologicalOrder(photos);
    DisjointSet components(photos.size());
    for (qsizetype position = 1; position < order.size(); ++position) {
        if (areLinked(photos[order[position - 1]], photos[order[position]]))
            components.unite(order[position - 1], order[position]);
    }
    for (const QList<qsizetype>& duplicates : exactDuplicates) {
        for (const qsizetype index : duplicates)
            components.unite(duplicates.first(), index);
    }
    return collectGroups(components, order);
}

QList<qsizetype> PhotoGrouper::chronologicalOrder(const QList<PhotoRecord>& photos) const
{
    QList<qint64> timestamps;
    timestamps.reserve(photos.size());
    for (const PhotoRecord& photo : photos)
        timestamps.append(photo.timestampMilliseconds());

    QList<qsizetype> order(photos.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(),
                     [&](qsizetype first, qsizetype second) { return timestamps[first] < timestamps[second]; });
    return order;
}

bool PhotoGrouper::areLinked(const PhotoRecord& previous, const PhotoRecord& next) const
{
    const qint64 gap = next.timestampMilliseconds() - previous.timestampMilliseconds();
    if (gap > m_parameters.maximumTimeGapMilliseconds)
        return false;

    const auto& previousPosition = previous.metadata.position;
    const auto& nextPosition = next.metadata.position;
    if (previousPosition && nextPosition)
        return GeoDistance::metersBetween(*previousPosition, *nextPosition) <= m_parameters.maximumDistanceMeters;
    return true;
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
