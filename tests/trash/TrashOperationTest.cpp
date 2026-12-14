#include "trash/SystemTrash.h"
#include "trash/TrashOperation.h"

#include <QTemporaryDir>
#include <QTest>

class TrashOperationTest : public QObject
{
    Q_OBJECT

private:
    QList<PhotoRecord> m_photos;
    QStringList m_movedPaths;

    TrashOperation fakeOperation(const QString& failingPath = {})
    {
        return TrashOperation([this, failingPath](const QString& path) -> std::optional<QString> {
            if (path == failingPath)
                return QString("in use");
            m_movedPaths.append(path);
            return std::nullopt;
        });
    }

private slots:
    void init()
    {
        m_movedPaths.clear();
        m_photos.clear();
        for (const QString path : {"C:/photos/a.jpg", "C:/photos/b.jpg", "C:/photos/c.jpg"}) {
            PhotoRecord photo;
            photo.file.path = path;
            photo.file.size = 100;
            m_photos.append(photo);
        }
    }

    void movesEveryRequestedPhoto()
    {
        const TrashReport report = fakeOperation().run(m_photos, {0, 2}, {});
        QCOMPARE(m_movedPaths, QStringList({"C:/photos/a.jpg", "C:/photos/c.jpg"}));
        QCOMPARE(report.movedPhotoIndexes, (QList<qsizetype>{0, 2}));
        QCOMPARE(report.movedBytes, 200);
        QVERIFY(report.failures.isEmpty());
        QVERIFY(!report.stopped);
    }

    void failureIsReportedAndOthersContinue()
    {
        const TrashReport report = fakeOperation("C:/photos/b.jpg").run(m_photos, {0, 1, 2}, {});
        QCOMPARE(report.movedPhotoIndexes, (QList<qsizetype>{0, 2}));
        QCOMPARE(report.failures.size(), 1);
        QCOMPARE(report.failures.first().photoIndex, 1);
        QCOMPARE(report.failures.first().reason, QString("in use"));
    }

    void progressCanStop()
    {
        QList<qsizetype> progress;
        const TrashReport report = fakeOperation().run(m_photos, {0, 1, 2}, [&progress](qsizetype processed, qsizetype) {
            progress.append(processed);
            return processed < 1;
        });
        QCOMPARE(progress, (QList<qsizetype>{0, 1}));
        QCOMPARE(report.movedPhotoIndexes, QList<qsizetype>{0});
        QVERIFY(report.stopped);
    }

    void progressReachesTotal()
    {
        qsizetype last = -1;
        fakeOperation().run(m_photos, {0, 1}, [&last](qsizetype processed, qsizetype) {
            last = processed;
            return true;
        });
        QCOMPARE(last, 2);
    }

    void systemTrashAvailableOnLocalDrive()
    {
        QTemporaryDir directory;
        QVERIFY(SystemTrash::isAvailable(directory.path()));
    }

    void systemTrashReportsMissingFile()
    {
        QTemporaryDir directory;
        const std::optional<QString> error = SystemTrash::moveToTrash(directory.filePath("missing.jpg"));
        QVERIFY(error.has_value());
        QVERIFY(!error->contains("0x"));
    }
};

QTEST_GUILESS_MAIN(TrashOperationTest)
#include "TrashOperationTest.moc"
