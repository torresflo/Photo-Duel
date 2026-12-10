#include "metadata/ExifParser.h"
#include "support/TiffBuilder.h"

#include <QTest>
#include <QTimeZone>

class ExifParserTest : public QObject
{
    Q_OBJECT

private:
    using Directory = TiffBuilder::Directory;

    TiffBuilder buildPixelLikeExif(bool littleEndian) const
    {
        TiffBuilder builder(littleEndian);
        builder.addAscii(Directory::Primary, 0x010F, "Google");
        builder.addAscii(Directory::Primary, 0x0110, "Pixel 8");
        builder.addShort(Directory::Primary, 0x0112, 6);
        builder.addAscii(Directory::Exif, 0x9003, "2026:09:18 12:22:33");
        builder.addAscii(Directory::Exif, 0x9291, "893");
        builder.addAscii(Directory::Exif, 0x9011, "+09:00");
        builder.addLong(Directory::Exif, 0xA002, 4080);
        builder.addLong(Directory::Exif, 0xA003, 3072);
        builder.addRationals(Directory::Exif, 0x829A, {{1, 250}});
        builder.addRationals(Directory::Exif, 0x829D, {{168, 100}});
        builder.addShort(Directory::Exif, 0x8827, 64);
        builder.addRationals(Directory::Exif, 0x920A, {{690, 100}});
        builder.addShort(Directory::Exif, 0xA405, 24);
        builder.addRationals(Directory::Exif, 0xA404, {{200, 100}});
        builder.addAscii(Directory::Exif, 0xA434, "Pixel 8 back camera 6.90mm f/1.68");
        return builder;
    }

private slots:
    void parsesCaptureTimeWithSubsecondsAndOffset_data()
    {
        QTest::addColumn<bool>("littleEndian");
        QTest::newRow("little endian") << true;
        QTest::newRow("big endian") << false;
    }

    void parsesCaptureTimeWithSubsecondsAndOffset()
    {
        QFETCH(bool, littleEndian);
        const PhotoMetadata metadata = ExifParser().parse(buildPixelLikeExif(littleEndian).build(), 0);

        QVERIFY(metadata.captureTime.has_value());
        const QDateTime expected(QDate(2026, 9, 18), QTime(12, 22, 33, 893), QTimeZone::fromSecondsAheadOfUtc(9 * 3600));
        QCOMPARE(metadata.captureTime->toMSecsSinceEpoch(), expected.toMSecsSinceEpoch());
        QCOMPARE(metadata.captureTime->offsetFromUtc(), 9 * 3600);
    }

    void parsesCameraAndExposure()
    {
        const PhotoMetadata metadata = ExifParser().parse(buildPixelLikeExif(true).build(), 0);

        QCOMPARE(metadata.cameraMake, QString("Google"));
        QCOMPARE(metadata.cameraModel, QString("Pixel 8"));
        QCOMPARE(metadata.orientation, 6);
        QCOMPARE(metadata.pixelSize, QSize(4080, 3072));
        QCOMPARE(metadata.exposureTimeSeconds.value_or(0), 0.004);
        QCOMPARE(metadata.apertureFNumber.value_or(0), 1.68);
        QCOMPARE(metadata.isoSensitivity.value_or(0), 64);
        QCOMPARE(metadata.focalLengthMillimeters.value_or(0), 6.9);
        QCOMPARE(metadata.equivalentFocalLengthMillimeters.value_or(0), 24.0);
        QCOMPARE(metadata.digitalZoomRatio.value_or(0), 2.0);
        QCOMPARE(metadata.lensModel, QString("Pixel 8 back camera 6.90mm f/1.68"));
    }

    void readsZeroDigitalZoomAsNoZoom()
    {
        TiffBuilder builder;
        builder.addRationals(Directory::Exif, 0xA404, {{0, 100}});
        builder.addShort(Directory::Exif, 0xA405, 0);
        const PhotoMetadata metadata = ExifParser().parse(builder.build(), 0);

        QCOMPARE(metadata.digitalZoomRatio.value_or(0), 1.0);
        QVERIFY(!metadata.equivalentFocalLengthMillimeters.has_value());
    }

    void leavesMissingZoomAndLensUnknown()
    {
        TiffBuilder builder;
        builder.addAscii(Directory::Exif, 0x9003, "2026:09:18 12:22:33");
        const PhotoMetadata metadata = ExifParser().parse(builder.build(), 0);

        QVERIFY(!metadata.digitalZoomRatio.has_value());
        QVERIFY(!metadata.equivalentFocalLengthMillimeters.has_value());
        QVERIFY(metadata.lensModel.isEmpty());
    }

    void treatsTimeWithoutOffsetAsUtcWallClock()
    {
        TiffBuilder builder;
        builder.addAscii(Directory::Exif, 0x9003, "2026:09:18 12:22:33");
        const PhotoMetadata metadata = ExifParser().parse(builder.build(), 0);

        QVERIFY(metadata.captureTime.has_value());
        QCOMPARE(metadata.captureTime->offsetFromUtc(), 0);
        QCOMPARE(metadata.captureTime->time(), QTime(12, 22, 33));
    }

    void padsShortSubseconds()
    {
        TiffBuilder builder;
        builder.addAscii(Directory::Exif, 0x9003, "2026:09:18 12:22:33");
        builder.addAscii(Directory::Exif, 0x9291, "5");
        const PhotoMetadata metadata = ExifParser().parse(builder.build(), 0);

        QCOMPARE(metadata.captureTime->time().msec(), 500);
    }

    void fallsBackToPrimaryDateTime()
    {
        TiffBuilder builder;
        builder.addAscii(Directory::Primary, 0x0132, "2025:01:02 03:04:05");
        const PhotoMetadata metadata = ExifParser().parse(builder.build(), 0);

        QVERIFY(metadata.captureTime.has_value());
        QCOMPARE(metadata.captureTime->date(), QDate(2025, 1, 2));
    }

    void ignoresZeroDate()
    {
        TiffBuilder builder;
        builder.addAscii(Directory::Exif, 0x9003, "0000:00:00 00:00:00");
        QVERIFY(!ExifParser().parse(builder.build(), 0).captureTime.has_value());
    }

    void parsesGpsPositionWithHemispheres()
    {
        TiffBuilder builder(false);
        builder.addAscii(Directory::Gps, 0x0001, "S");
        builder.addRationals(Directory::Gps, 0x0002, {{35, 1}, {39, 1}, {315, 10}});
        builder.addAscii(Directory::Gps, 0x0003, "W");
        builder.addRationals(Directory::Gps, 0x0004, {{139, 1}, {42, 1}, {0, 1}});
        const PhotoMetadata metadata = ExifParser().parse(builder.build(), 0);

        QVERIFY(metadata.position.has_value());
        QCOMPARE(metadata.position->latitude, -(35.0 + 39.0 / 60.0 + 31.5 / 3600.0));
        QCOMPARE(metadata.position->longitude, -(139.0 + 42.0 / 60.0));
    }

    void ignoresNullIslandPosition()
    {
        TiffBuilder builder;
        builder.addAscii(Directory::Gps, 0x0001, "N");
        builder.addRationals(Directory::Gps, 0x0002, {{0, 1}, {0, 1}, {0, 1}});
        builder.addAscii(Directory::Gps, 0x0003, "E");
        builder.addRationals(Directory::Gps, 0x0004, {{0, 1}, {0, 1}, {0, 1}});
        QVERIFY(!ExifParser().parse(builder.build(), 0).position.has_value());
    }

    void locatesEmbeddedThumbnailInFile()
    {
        const QByteArray thumbnail("\xFF\xD8thumbnail-bytes\xFF\xD9", 19);
        TiffBuilder builder = buildPixelLikeExif(true);
        builder.setThumbnail(thumbnail);
        const QByteArray tiff = builder.build();
        const qint64 tiffOffsetInFile = 12;
        const PhotoMetadata metadata = ExifParser().parse(tiff, tiffOffsetInFile);

        QVERIFY(metadata.embeddedThumbnail.has_value());
        QCOMPARE(metadata.embeddedThumbnail->length, thumbnail.size());
        const qint64 offsetInTiff = metadata.embeddedThumbnail->offset - tiffOffsetInFile;
        QCOMPARE(tiff.mid(offsetInTiff, thumbnail.size()), thumbnail);
    }

    void rejectsInvalidHeader()
    {
        const PhotoMetadata metadata = ExifParser().parse(QByteArray("not a tiff header at all"), 0);
        QVERIFY(!metadata.captureTime.has_value());
        QCOMPARE(metadata.orientation, 1);
    }

    void survivesTruncatedData()
    {
        TiffBuilder builder = buildPixelLikeExif(true);
        builder.setThumbnail(QByteArray("\xFF\xD8\x00\x00\xFF\xD9", 6));
        const QByteArray tiff = builder.build();
        for (qsizetype length = 0; length < tiff.size(); ++length)
            ExifParser().parse(tiff.left(length), 0);
    }
};

QTEST_GUILESS_MAIN(ExifParserTest)
#include "ExifParserTest.moc"
