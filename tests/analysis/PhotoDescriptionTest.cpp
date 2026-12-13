#include "analysis/PhotoDescription.h"

#include <QLocale>
#include <QTest>

class PhotoDescriptionTest : public QObject
{
    Q_OBJECT

private:
    PhotoRecord photo(int orientation, QSize pixelSize) const
    {
        PhotoRecord record;
        record.file.path = "C:/Photos/IMG_0042.jpg";
        record.file.size = 3 * 1024 * 1024;
        record.metadata.orientation = orientation;
        record.metadata.pixelSize = pixelSize;
        return record;
    }

private slots:
    void exposureListsEveryKnownValue()
    {
        PhotoMetadata metadata;
        metadata.exposureTimeSeconds = 1.0 / 250.0;
        metadata.apertureFNumber = 2.8;
        metadata.isoSensitivity = 400;
        metadata.focalLengthMillimeters = 24.0;

        QCOMPARE(PhotoDescription::exposure(metadata), QString("1/250 s · f/2.8 · ISO 400 · 24.0 mm"));
    }

    void longExposureInSeconds()
    {
        PhotoMetadata metadata;
        metadata.exposureTimeSeconds = 2.5;

        QCOMPARE(PhotoDescription::exposure(metadata), QString("2.5 s"));
    }

    void exposureSkipsMissingAndZeroValues()
    {
        PhotoMetadata metadata;
        metadata.exposureTimeSeconds = 0.0;
        metadata.isoSensitivity = 100;

        QCOMPARE(PhotoDescription::exposure(metadata), QString("ISO 100"));
        QVERIFY(PhotoDescription::exposure(PhotoMetadata()).isEmpty());
    }

    void summaryShowsNameOrientedSizeAndFileSize()
    {
        const PhotoRecord rotated = photo(6, QSize(4000, 3000));
        const QString size = QLocale().formattedDataSize(rotated.file.size);

        QCOMPARE(PhotoDescription::summary(rotated), QString("IMG_0042.jpg · 3000 × 4000 · %1").arg(size));
    }

    void summarySkipsUnknownPixelSize()
    {
        PhotoRecord record = photo(1, QSize());
        record.metadata.isoSensitivity = 200;
        const QString size = QLocale().formattedDataSize(record.file.size);

        QCOMPARE(PhotoDescription::summary(record), QString("IMG_0042.jpg · %1 · ISO 200").arg(size));
    }
};

QTEST_GUILESS_MAIN(PhotoDescriptionTest)
#include "PhotoDescriptionTest.moc"
