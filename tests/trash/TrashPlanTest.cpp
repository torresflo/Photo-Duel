#include "culling/CullingSession.h"
#include "culling/DecisionStore.h"
#include "trash/TrashPlan.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TrashPlanTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;
    QList<PhotoRecord> m_photos;

private slots:
    void init()
    {
        QFile::remove(FolderDatabase::filePath(m_directory.path(), DecisionStore::fileName));
        m_photos.clear();
        for (const QString fileName : {"a.jpg", "b.jpg", "c.jpg", "d.jpg"}) {
            PhotoRecord photo;
            photo.file.path = QDir(m_directory.path()).filePath(fileName);
            photo.file.size = 1000 * (m_photos.size() + 1);
            m_photos.append(photo);
        }
    }

    void listsRejectedPhotosWithTheirSize()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        session.setDecisions({{0, Decision::Keep}, {1, Decision::Reject}, {3, Decision::Reject}});

        const TrashPlan plan = TrashPlan::create(m_photos, {}, session);

        QCOMPARE(plan.photoIndexes, (QList<qsizetype>{1, 3}));
        QCOMPARE(plan.totalBytes, 6000);
        QCOMPARE(plan.untouchedPhotoCount, 2);
    }

    void countsGroupsWithEveryPhotoRejected()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        session.setDecisions({{0, Decision::Reject}, {1, Decision::Reject}, {2, Decision::Reject}, {3, Decision::Keep}});

        const TrashPlan plan = TrashPlan::create(m_photos, {PhotoGroup{{0, 1}}, PhotoGroup{{2, 3}}}, session);

        QCOMPARE(plan.fullyRejectedGroupCount, 1);
    }

    void emptyWithoutRejection()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        const TrashPlan plan = TrashPlan::create(m_photos, {PhotoGroup{{0, 1}}}, session);
        QVERIFY(plan.photoIndexes.isEmpty());
        QCOMPARE(plan.fullyRejectedGroupCount, 0);
    }
};

QTEST_GUILESS_MAIN(TrashPlanTest)
#include "TrashPlanTest.moc"
