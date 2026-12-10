#include "culling/CullingSession.h"
#include "culling/DecisionCommand.h"
#include "culling/DecisionStore.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUndoStack>

class CullingSessionTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;
    QList<PhotoRecord> m_photos;

    QList<PhotoRecord> photos(const QStringList& fileNames) const
    {
        QList<PhotoRecord> result;
        for (const QString& fileName : fileNames) {
            PhotoRecord photo;
            photo.file.path = QDir(m_directory.path()).filePath(fileName);
            result.append(photo);
        }
        return result;
    }

private slots:
    void init()
    {
        QVERIFY(m_directory.isValid());
        QFile::remove(FolderDatabase::filePath(m_directory.path(), DecisionStore::fileName));
        m_photos = photos({"a.jpg", "b.jpg", "c.jpg"});
    }

    void startsUndecided()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        QCOMPARE(session.decision(0), Decision::Undecided);
        QCOMPARE(session.count(Decision::Undecided), 3);
        QCOMPARE(session.decision(42), Decision::Undecided);
    }

    void setDecisionsNotifiesSortedChangedPhotos()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        QSignalSpy spy(&session, &CullingSession::decisionsChanged);

        session.setDecisions({{2, Decision::Reject}, {0, Decision::Keep}, {7, Decision::Keep}});

        QCOMPARE(spy.size(), 1);
        QCOMPARE(spy.first().first().value<QList<qsizetype>>(), (QList<qsizetype>{0, 2}));
        QCOMPARE(session.count(Decision::Keep), 1);
        QCOMPARE(session.count(Decision::Reject), 1);
    }

    void decisionsAreRestoredByFileName()
    {
        {
            CullingSession session;
            session.open(m_directory.path(), m_photos);
            session.setDecisions({{1, Decision::Keep}, {2, Decision::Reject}});
        }
        CullingSession reopened;
        reopened.open(m_directory.path(), photos({"c.jpg", "new.jpg", "b.jpg"}));
        QCOMPARE(reopened.decision(0), Decision::Reject);
        QCOMPARE(reopened.decision(1), Decision::Undecided);
        QCOMPARE(reopened.decision(2), Decision::Keep);
    }

    void groupIsDoneWhenNoPhotoIsUndecided()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        const PhotoGroup group{{0, 1}};
        session.setDecisions({{0, Decision::Keep}});
        QVERIFY(!session.isDone(group));
        QCOMPARE(session.count(group, Decision::Keep), 1);

        session.setDecisions({{1, Decision::Reject}});
        QVERIFY(session.isDone(group));
        QVERIFY(!session.isDone(PhotoGroup{}));
    }

    void commandUndoAndRedo()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        session.setDecisions({{0, Decision::Reject}});
        QUndoStack stack;

        stack.push(new DecisionCommand(session, {{0, Decision::Keep}, {1, Decision::Reject}}, "keep"));
        QCOMPARE(session.decision(0), Decision::Keep);
        QCOMPARE(session.decision(1), Decision::Reject);

        stack.undo();
        QCOMPARE(session.decision(0), Decision::Reject);
        QCOMPARE(session.decision(1), Decision::Undecided);

        stack.redo();
        QCOMPARE(session.decision(1), Decision::Reject);
    }

    void commandIgnoresUnchangedPhotos()
    {
        CullingSession session;
        session.open(m_directory.path(), m_photos);
        session.setDecisions({{0, Decision::Keep}});

        const DecisionCommand unchanged(session, {{0, Decision::Keep}}, "keep");
        QVERIFY(!unchanged.changesAnything());

        const DecisionCommand partial(session, {{0, Decision::Keep}, {2, Decision::Reject}}, "reject");
        QCOMPARE(partial.photoIndexes(), QList<qsizetype>{2});
    }
};

QTEST_GUILESS_MAIN(CullingSessionTest)
#include "CullingSessionTest.moc"
