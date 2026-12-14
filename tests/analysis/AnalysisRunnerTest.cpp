#include "analysis/AnalysisRunner.h"
#include "support/TiffBuilder.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class AnalysisRunnerTest : public QObject
{
    Q_OBJECT

private:
    static constexpr int finishTimeoutMilliseconds = 20000;

    void writeJpeg(const QTemporaryDir& directory, const QString& name, const QString& captureTime, QColor color) const
    {
        QImage image(160, 120, QImage::Format_RGB32);
        image.fill(color);
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "JPG");

        TiffBuilder builder;
        builder.addAscii(TiffBuilder::Directory::Exif, 0x9003, captureTime);
        QFile file(directory.filePath(name));
        if (!file.open(QIODevice::WriteOnly))
            qFatal("Cannot write test file");
        file.write(TiffBuilder::wrapInJpeg(builder.build(), jpeg));
    }

    void writeBurstAndIsolatedPhoto(const QTemporaryDir& directory) const
    {
        writeJpeg(directory, "burst-1.jpg", "2026:09:18 12:00:00", Qt::darkCyan);
        writeJpeg(directory, "burst-2.jpg", "2026:09:18 12:00:01", Qt::darkCyan);
        writeJpeg(directory, "alone.jpg", "2026:09:18 18:00:00", Qt::darkRed);
    }

    FolderAnalysis finishedAnalysis(const QSignalSpy& finished) const
    {
        return finished.last().first().value<FolderAnalysis>();
    }

private slots:
    void analyzeReportsResultsThenFinishes()
    {
        QTemporaryDir directory;
        writeBurstAndIsolatedPhoto(directory);
        AnalysisRunner runner;
        QSignalSpy photosRead(&runner, &AnalysisRunner::photosRead);
        QSignalSpy groupsFound(&runner, &AnalysisRunner::groupsFound);
        QSignalSpy finished(&runner, &AnalysisRunner::finished);

        runner.analyze(directory.path(), {}, true);

        QVERIFY(runner.isRunning());
        QVERIFY(finished.wait(finishTimeoutMilliseconds));
        QVERIFY(!runner.isRunning());
        QCOMPARE(photosRead.size(), 1);
        QCOMPARE(photosRead.first().first().value<QList<PhotoRecord>>().size(), 3);
        QVERIFY(!groupsFound.isEmpty());
        const FolderAnalysis analysis = finishedAnalysis(finished);
        QCOMPARE(analysis.folderPath, directory.path());
        QCOMPARE(analysis.groups.size(), 1);
    }

    void regroupDoesNotReadPhotosAgain()
    {
        QTemporaryDir directory;
        writeBurstAndIsolatedPhoto(directory);
        const FolderAnalysis first = FolderAnalyzer().analyze(directory.path());
        AnalysisRunner runner;
        QSignalSpy photosRead(&runner, &AnalysisRunner::photosRead);
        QSignalSpy finished(&runner, &AnalysisRunner::finished);
        GroupingParameters wider;
        wider.maximumTimeGapMilliseconds = 24 * 60 * 60 * 1000;
        wider.splitsByHashDistance = false;
        wider.splitsByColorDifference = false;

        runner.regroup(first, wider, true);

        QVERIFY(finished.wait(finishTimeoutMilliseconds));
        QVERIFY(photosRead.isEmpty());
        QCOMPARE(finishedAnalysis(finished).groups.first().photoIndexes.size(), 3);
    }

    void stopWithoutAnalysisReturnsNothing()
    {
        AnalysisRunner runner;

        QVERIFY(!runner.stop().has_value());
    }

    void stopReturnsTheLastResult()
    {
        QTemporaryDir directory;
        writeBurstAndIsolatedPhoto(directory);
        AnalysisRunner runner;
        QSignalSpy finished(&runner, &AnalysisRunner::finished);
        runner.analyze(directory.path(), {}, true);
        QVERIFY(finished.wait(finishTimeoutMilliseconds));

        const std::optional<FolderAnalysis> stopped = runner.stop();

        QVERIFY(stopped.has_value());
        QCOMPARE(stopped->folderPath, directory.path());
        QCOMPARE(stopped->photos.size(), 3);
    }

    void newAnalysisDropsTheStoppedOne()
    {
        QTemporaryDir firstDirectory;
        QTemporaryDir secondDirectory;
        writeBurstAndIsolatedPhoto(firstDirectory);
        writeBurstAndIsolatedPhoto(secondDirectory);
        AnalysisRunner runner;
        QSignalSpy finished(&runner, &AnalysisRunner::finished);

        runner.analyze(firstDirectory.path(), {}, true);
        runner.analyze(secondDirectory.path(), {}, true);

        QVERIFY(finished.wait(finishTimeoutMilliseconds));
        QTest::qWait(200);
        QCOMPARE(finished.size(), 1);
        QCOMPARE(finishedAnalysis(finished).folderPath, secondDirectory.path());
    }
};

QTEST_GUILESS_MAIN(AnalysisRunnerTest)
#include "AnalysisRunnerTest.moc"
