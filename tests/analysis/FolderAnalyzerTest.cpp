#include "analysis/AnalysisCache.h"
#include "analysis/FolderAnalyzer.h"
#include "support/TiffBuilder.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTest>

class FolderAnalyzerTest : public QObject
{
    Q_OBJECT

private:
    QImage scene(int seed, int brightness) const
    {
        QImage image(320, 240, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        QRandomGenerator random(seed);
        for (int shape = 0; shape < 10; ++shape) {
            painter.setBrush(QColor::fromRgb(random.generate()));
            painter.drawEllipse(random.bounded(300), random.bounded(220), 20 + random.bounded(120), 20 + random.bounded(120));
        }
        painter.fillRect(image.rect(), QColor(255, 255, 255, brightness));
        return image;
    }

    QString writeJpeg(const QTemporaryDir& directory, const QString& name, const QString& captureTime, int seed,
                      int brightness = 0) const
    {
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        scene(seed, brightness).save(&buffer, "JPG");

        TiffBuilder builder;
        builder.addAscii(TiffBuilder::Directory::Exif, 0x9003, captureTime);
        const QString path = directory.filePath(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            qFatal("Cannot write test file");
        file.write(TiffBuilder::wrapInJpeg(builder.build(), jpeg));
        return path;
    }

    QStringList groupFileNames(const FolderAnalysis& analysis, const PhotoGroup& group) const
    {
        QStringList names;
        for (const qsizetype index : group.photoIndexes)
            names.append(QFileInfo(analysis.photos[index].file.path).fileName());
        return names;
    }

    void replaceCaptureTimeKeepingSizeAndDate(const QString& path, const QByteArray& from, const QByteArray& to) const
    {
        const QDateTime modified = QFileInfo(path).lastModified();
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QByteArray content = file.readAll();
        content.replace(from, to);
        QVERIFY(file.seek(0));
        file.write(content);
        // Linux updates the modification time when the buffered content reaches the file, so it goes first.
        QVERIFY(file.flush());
        QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
    }

private slots:
    void groupsBurstAndIgnoresIsolatedPhoto()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "burst-1.jpg", "2026:09:18 12:00:00", 1);
        writeJpeg(directory, "burst-2.jpg", "2026:09:18 12:00:01", 1, 20);
        writeJpeg(directory, "burst-3.jpg", "2026:09:18 12:00:02", 1, 40);
        writeJpeg(directory, "alone.jpg", "2026:09:18 13:00:00", 2);

        const FolderAnalysis analysis = FolderAnalyzer().analyze(directory.path());

        QCOMPARE(analysis.photos.size(), 4);
        QCOMPARE(analysis.groups.size(), 1);
        QCOMPARE(groupFileNames(analysis, analysis.groups.first()),
                 QStringList({"burst-1.jpg", "burst-2.jpg", "burst-3.jpg"}));
    }

    void splitsBurstWhenSceneChanges()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 3);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:01", 3, 20);
        writeJpeg(directory, "c.jpg", "2026:09:18 12:00:02", 4);
        writeJpeg(directory, "d.jpg", "2026:09:18 12:00:03", 4, 20);

        const FolderAnalysis analysis = FolderAnalyzer().analyze(directory.path());

        QCOMPARE(analysis.groups.size(), 2);
        QCOMPARE(groupFileNames(analysis, analysis.groups[0]), QStringList({"a.jpg", "b.jpg"}));
        QCOMPARE(groupFileNames(analysis, analysis.groups[1]), QStringList({"c.jpg", "d.jpg"}));
    }

    void reportsProgressThroughCallbacks()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 5);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:01", 5, 20);
        writeJpeg(directory, "c.jpg", "2026:09:18 14:00:00", 6);
        writeJpeg(directory, "d.jpg", "2026:09:18 14:00:01", 6, 20);

        qsizetype photosRead = 0;
        qsizetype groupsFound = 0;
        qsizetype lastProcessed = 0;
        qsizetype lastTotal = 0;
        AnalysisStep lastStep = AnalysisStep::Grouping;
        QHash<qsizetype, PhotoScores> scored;
        AnalysisCallbacks callbacks;
        callbacks.photosRead = [&](const QList<PhotoRecord>& photos) { photosRead = photos.size(); };
        callbacks.groupsFound = [&](const QList<PhotoGroup>& groups) { groupsFound += groups.size(); };
        callbacks.photosScored = [&](const QHash<qsizetype, PhotoScores>& scores) { scored.insert(scores); };
        callbacks.progressChanged = [&](AnalysisStep step, qsizetype processed, qsizetype total) {
            lastStep = step;
            lastProcessed = processed;
            lastTotal = total;
        };

        const FolderAnalysis analysis = FolderAnalyzer().analyze(directory.path(), callbacks);

        QCOMPARE(photosRead, 4);
        QCOMPARE(groupsFound, analysis.groups.size());
        QCOMPARE(groupsFound, 2);
        QCOMPARE(lastStep, AnalysisStep::ScoringSharpness);
        QCOMPARE(lastProcessed, 4);
        QCOMPARE(lastTotal, 4);
        QCOMPARE(scored.size(), 4);
    }

    void scoresSharpnessOfGroupedPhotosOnly()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 11);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:01", 11, 20);
        writeJpeg(directory, "alone.jpg", "2026:09:18 18:00:00", 12);

        FolderAnalyzer().analyze(directory.path());
        const QHash<QString, PhotoRecord> cached = AnalysisCache(directory.path()).load(directory.path());

        QVERIFY(cached["a.jpg"].sharpness.value_or(0.0) > 0.0);
        QVERIFY(cached["b.jpg"].sharpness.value_or(0.0) > 0.0);
        QVERIFY(!cached["alone.jpg"].sharpness.has_value());
        QVERIFY(cached["a.jpg"].faces.has_value());
        QVERIFY(cached["a.jpg"].faces->faces.isEmpty());
        QVERIFY(!cached["alone.jpg"].faces.has_value());
    }

    void scoresFacesOnlyWhenAnalyzingThem()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 11);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:01", 11, 20);

        const FolderAnalysis withoutFaces = FolderAnalyzer({}, false).analyze(directory.path());
        QVERIFY(withoutFaces.photos[0].sharpness.has_value());
        QVERIFY(!withoutFaces.photos[0].faces.has_value());

        const FolderAnalysis withFaces = FolderAnalyzer({}, true).regroup(withoutFaces);
        QVERIFY(withFaces.photos[0].faces.has_value());
        QVERIFY(withFaces.photos[1].faces.has_value());
    }

    void regroupAppliesNewParametersWithoutRereading()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 14);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:05", 14, 20);
        writeJpeg(directory, "c.jpg", "2026:09:18 12:00:25", 14, 40);
        const FolderAnalysis first = FolderAnalyzer().analyze(directory.path());
        QCOMPARE(first.groups.size(), 1);
        QCOMPARE(first.groups.first().photoIndexes.size(), 2);

        bool photosRead = false;
        AnalysisCallbacks callbacks;
        callbacks.photosRead = [&](const QList<PhotoRecord>&) { photosRead = true; };
        GroupingParameters wider;
        wider.maximumTimeGapMilliseconds = 30000;
        const FolderAnalysis regrouped = FolderAnalyzer(wider).regroup(first, callbacks);

        QVERIFY(!photosRead);
        QCOMPARE(regrouped.groups.size(), 1);
        QCOMPARE(regrouped.groups.first().photoIndexes, (QList<qsizetype>{0, 1, 2}));
        QVERIFY(regrouped.photos[2].perceptualHash.has_value());
        QVERIFY(regrouped.photos[2].sharpness.has_value());
        QVERIFY(AnalysisCache(directory.path()).load(directory.path())["c.jpg"].sharpness.has_value());
    }

    void stopsWhenRequested()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 13);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:01", 13, 20);

        AnalysisCallbacks callbacks;
        callbacks.isStopRequested = [] { return true; };
        const FolderAnalysis analysis = FolderAnalyzer().analyze(directory.path(), callbacks);

        QCOMPARE(analysis.photos.size(), 2);
        QVERIFY(analysis.groups.isEmpty());
        QVERIFY(!analysis.photos[0].sharpness.has_value());
    }

    void storesVisualSignaturesInCache()
    {
        QTemporaryDir directory;
        writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 7);
        writeJpeg(directory, "b.jpg", "2026:09:18 12:00:01", 7, 20);
        writeJpeg(directory, "alone.jpg", "2026:09:18 18:00:00", 8);

        FolderAnalyzer().analyze(directory.path());
        const QHash<QString, PhotoRecord> cached = AnalysisCache(directory.path()).load(directory.path());

        QCOMPARE(cached.size(), 3);
        QVERIFY(cached["a.jpg"].perceptualHash.has_value());
        QVERIFY(cached["b.jpg"].perceptualHash.has_value());
        QVERIFY(cached["a.jpg"].colorHistogram.has_value());
        QVERIFY(!cached["alone.jpg"].perceptualHash.has_value());
        QVERIFY(!cached["alone.jpg"].colorHistogram.has_value());
    }

    void reusesCacheForUnchangedFiles()
    {
        QTemporaryDir directory;
        const QString path = writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 9);
        FolderAnalyzer().analyze(directory.path());

        replaceCaptureTimeKeepingSizeAndDate(path, "2026:09:18 12:00:00", "2026:09:18 23:59:59");
        const FolderAnalysis analysis = FolderAnalyzer().analyze(directory.path());

        QCOMPARE(analysis.photos.first().metadata.captureTime->time(), QTime(12, 0));
    }

    void rereadsModifiedFiles()
    {
        QTemporaryDir directory;
        const QString path = writeJpeg(directory, "a.jpg", "2026:09:18 12:00:00", 10);
        FolderAnalyzer().analyze(directory.path());

        writeJpeg(directory, "a.jpg", "2026:09:18 23:59:59", 10, 60);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(60), QFileDevice::FileModificationTime));
        file.close();
        const FolderAnalysis analysis = FolderAnalyzer().analyze(directory.path());

        QCOMPARE(analysis.photos.first().metadata.captureTime->time(), QTime(23, 59, 59));
    }
};

QTEST_GUILESS_MAIN(FolderAnalyzerTest)
#include "FolderAnalyzerTest.moc"
