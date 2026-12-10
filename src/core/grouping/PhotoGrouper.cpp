#include "grouping/PhotoGrouper.h"

#include "grouping/DisjointSet.h"
#include "grouping/PhotoMatcher.h"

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
    linkMatchingPhotos(components, photos, order);
    if (m_parameters.groupsExactDuplicates)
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

void PhotoGrouper::linkMatchingPhotos(DisjointSet& components, const QList<PhotoRecord>& photos,
                                      const QList<qsizetype>& order) const
{
    // Comparing every earlier photo within the time gap, not only the previous one, lets
    // interleaved series (portrait / landscape, wide / tele) still form their own groups.
    const PhotoMatcher matcher(m_parameters);
    qsizetype windowStart = 0;
    for (qsizetype position = 1; position < order.size(); ++position) {
        const qsizetype later = order[position];
        while (!isWithinTimeGap(photos[order[windowStart]], photos[later]))
            ++windowStart;
        if (!m_parameters.comparesWholeTimeWindow)
            windowStart = std::max(windowStart, position - 1);
        for (qsizetype earlierPosition = position - 1; earlierPosition >= windowStart; --earlierPosition) {
            const qsizetype earlier = order[earlierPosition];
            if (components.find(earlier) != components.find(later) && matcher.matches(photos[earlier], photos[later]))
                components.unite(earlier, later);
        }
    }
}

bool PhotoGrouper::isWithinTimeGap(const PhotoRecord& earlier, const PhotoRecord& later) const
{
    return later.timestampMilliseconds() - earlier.timestampMilliseconds() <= m_parameters.maximumTimeGapMilliseconds;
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
