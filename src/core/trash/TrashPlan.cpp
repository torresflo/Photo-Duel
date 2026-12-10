#include "trash/TrashPlan.h"

#include "culling/CullingSession.h"

TrashPlan TrashPlan::create(const QList<PhotoRecord>& photos, const QList<PhotoGroup>& groups,
                            const CullingSession& session)
{
    TrashPlan plan;
    for (qsizetype photoIndex = 0; photoIndex < photos.size(); ++photoIndex) {
        if (session.decision(photoIndex) != Decision::Reject)
            continue;
        plan.photoIndexes.append(photoIndex);
        plan.totalBytes += photos[photoIndex].file.size;
    }
    plan.untouchedPhotoCount = photos.size() - plan.photoIndexes.size();
    for (const PhotoGroup& group : groups) {
        if (session.count(group, Decision::Reject) == group.photoIndexes.size())
            ++plan.fullyRejectedGroupCount;
    }
    return plan;
}
