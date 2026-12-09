#pragma once

#include "PhotoGrouper.h"
#include "PhotoRecord.h"

#include <QList>

class CullingSession;

struct TrashPlan
{
    QList<qsizetype> photoIndexes;
    qint64 totalBytes = 0;
    qsizetype untouchedPhotoCount = 0;
    qsizetype fullyRejectedGroupCount = 0;

    static TrashPlan create(const QList<PhotoRecord>& photos, const QList<PhotoGroup>& groups,
                            const CullingSession& session);
};
