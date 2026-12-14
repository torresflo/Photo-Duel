#include "analysis/AnalysisCache.h"

#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

class AnalysisCacheTest : public QObject
{
    Q_OBJECT

private:
    PhotoRecord fullRecord(const QString& folderPath) const
    {
        PhotoRecord record;
        record.file.path = QDir(folderPath).filePath("PXL_1.jpg");
        record.file.size = 1234567;
        record.file.lastModified = QDateTime::fromMSecsSinceEpoch(1790000000123);
        PhotoMetadata& metadata = record.metadata;
        metadata.captureTime = QDateTime(QDate(2026, 9, 18), QTime(12, 22, 33, 893), QTimeZone::fromSecondsAheadOfUtc(9 * 3600));
        metadata.position = GeoPosition{35.0116, 135.7681};
        metadata.cameraMake = "Google";
        metadata.cameraModel = "Pixel 7 Pro";
        metadata.lensModel = "Pixel 7 Pro back camera 6.81mm f/1.85";
        metadata.orientation = 6;
        metadata.pixelSize = QSize(4080, 3072);
        metadata.exposureTimeSeconds = 0.004;
        metadata.apertureFNumber = 1.85;
        metadata.isoSensitivity = 64;
        metadata.focalLengthMillimeters = 6.81;
        metadata.equivalentFocalLengthMillimeters = 24.0;
        metadata.digitalZoomRatio = 1.5;
        metadata.embeddedThumbnail = ByteRange{1200, 29000};
        record.perceptualHash = 0xF00DCAFEDEADBEEFULL;
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(QColor(200, 40, 30));
        record.colorHistogram = ColorHistogram::fromImage(image);
        record.sharpness = 1234.5;
        record.faces = FaceAnalysis();
        record.faces->faces.append(FaceRegion{QRectF(0.25, 0.125, 0.2, 0.3), 56.5, 0.28});
        return record;
    }

    PhotoRecord minimalRecord(const QString& folderPath) const
    {
        PhotoRecord record;
        record.file.path = QDir(folderPath).filePath("image.png");
        record.file.size = 10;
        record.file.lastModified = QDateTime::fromMSecsSinceEpoch(1790000000000);
        record.metadata.captureTime = QDateTime(QDate(2026, 1, 2), QTime(3, 4, 5), QTimeZone::UTC);
        return record;
    }

private slots:
    void roundTripsAllFields()
    {
        QTemporaryDir directory;
        const PhotoRecord original = fullRecord(directory.path());
        {
            AnalysisCache cache(directory.path());
            QVERIFY(cache.isOpen());
            cache.store({original, minimalRecord(directory.path())});
        }
        QVERIFY(QFile::exists(FolderDatabase::filePath(directory.path(), AnalysisCache::fileName)));

        const QHash<QString, PhotoRecord> loaded = AnalysisCache(directory.path()).load(directory.path());

        QCOMPARE(loaded.size(), 2);
        const PhotoRecord& record = loaded["PXL_1.jpg"];
        QCOMPARE(record.file.path, original.file.path);
        QCOMPARE(record.file.size, original.file.size);
        QCOMPARE(record.file.lastModified.toMSecsSinceEpoch(), original.file.lastModified.toMSecsSinceEpoch());
        QCOMPARE(record.metadata.captureTime->toMSecsSinceEpoch(), original.metadata.captureTime->toMSecsSinceEpoch());
        QCOMPARE(record.metadata.captureTime->offsetFromUtc(), 9 * 3600);
        QCOMPARE(record.metadata.position->latitude, 35.0116);
        QCOMPARE(record.metadata.position->longitude, 135.7681);
        QCOMPARE(record.metadata.cameraModel, QString("Pixel 7 Pro"));
        QCOMPARE(record.metadata.lensModel, original.metadata.lensModel);
        QCOMPARE(record.metadata.equivalentFocalLengthMillimeters, original.metadata.equivalentFocalLengthMillimeters);
        QCOMPARE(record.metadata.digitalZoomRatio, original.metadata.digitalZoomRatio);
        QCOMPARE(record.metadata.orientation, 6);
        QCOMPARE(record.metadata.pixelSize, QSize(4080, 3072));
        QCOMPARE(record.metadata.exposureTimeSeconds, original.metadata.exposureTimeSeconds);
        QCOMPARE(record.metadata.isoSensitivity, original.metadata.isoSensitivity);
        QCOMPARE(record.metadata.embeddedThumbnail->offset, 1200);
        QCOMPARE(record.metadata.embeddedThumbnail->length, 29000);
        QCOMPARE(record.perceptualHash, original.perceptualHash);
        QCOMPARE(record.colorHistogram, original.colorHistogram);
        QCOMPARE(record.sharpness, original.sharpness);
        QVERIFY(record.faces == original.faces);
    }

    void keepsMissingValuesMissing()
    {
        QTemporaryDir directory;
        AnalysisCache(directory.path()).store({minimalRecord(directory.path())});

        const PhotoRecord record = AnalysisCache(directory.path()).load(directory.path()).value("image.png");

        QCOMPARE(record.metadata.captureTime->offsetFromUtc(), 0);
        QCOMPARE(record.metadata.captureTime->time(), QTime(3, 4, 5));
        QVERIFY(!record.metadata.position.has_value());
        QVERIFY(!record.metadata.exposureTimeSeconds.has_value());
        QVERIFY(!record.metadata.embeddedThumbnail.has_value());
        QVERIFY(!record.metadata.equivalentFocalLengthMillimeters.has_value());
        QVERIFY(!record.metadata.digitalZoomRatio.has_value());
        QVERIFY(!record.perceptualHash.has_value());
        QVERIFY(!record.colorHistogram.has_value());
        QVERIFY(!record.faces.has_value());
    }

    void storeReplacesPreviousContent()
    {
        QTemporaryDir directory;
        AnalysisCache cache(directory.path());
        cache.store({fullRecord(directory.path()), minimalRecord(directory.path())});
        cache.store({minimalRecord(directory.path())});

        QCOMPARE(cache.load(directory.path()).keys(), QStringList({"image.png"}));
    }

    void resetsOutdatedSchema()
    {
        QTemporaryDir directory;
        {
            QVERIFY(QDir(directory.path()).mkpath(FolderDatabase::directoryName));
            QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", "outdated");
            database.setDatabaseName(FolderDatabase::filePath(directory.path(), AnalysisCache::fileName));
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec("CREATE TABLE photos (file_name TEXT)"));
            QVERIFY(query.exec("PRAGMA user_version = 0"));
            database.close();
        }
        QSqlDatabase::removeDatabase("outdated");

        AnalysisCache cache(directory.path());
        QVERIFY(cache.isOpen());
        cache.store({fullRecord(directory.path())});
        QCOMPARE(cache.load(directory.path()).size(), 1);
    }
};

QTEST_GUILESS_MAIN(AnalysisCacheTest)
#include "AnalysisCacheTest.moc"
