#include "grouping/PhotoMatcher.h"

#include <QTest>

class PhotoMatcherTest : public QObject
{
    Q_OBJECT

private:
    PhotoRecord photo(const QSize& pixelSize = QSize(4080, 3072), int orientation = 1) const
    {
        PhotoRecord record;
        record.metadata.cameraMake = "Google";
        record.metadata.cameraModel = "Pixel 7 Pro";
        record.metadata.lensModel = "Pixel 7 Pro back camera 6.81mm f/1.85";
        record.metadata.pixelSize = pixelSize;
        record.metadata.orientation = orientation;
        return record;
    }

    PhotoRecord zoomed(double equivalentFocalLength, std::optional<double> digitalZoom) const
    {
        PhotoRecord record = photo();
        record.metadata.equivalentFocalLengthMillimeters = equivalentFocalLength;
        record.metadata.digitalZoomRatio = digitalZoom;
        return record;
    }

    PhotoRecord colored(const QColor& color) const
    {
        QImage image(16, 16, QImage::Format_RGB32);
        image.fill(color);
        PhotoRecord record = photo();
        record.colorHistogram = ColorHistogram::fromImage(image);
        return record;
    }

    bool matches(const PhotoRecord& first, const PhotoRecord& second, const GroupingParameters& parameters = {}) const
    {
        return PhotoMatcher(parameters).matches(first, second);
    }

private slots:
    void matchesIdenticalSettings()
    {
        QVERIFY(matches(photo(), photo()));
    }

    void splitsPortraitFromLandscape()
    {
        QVERIFY(!matches(photo(QSize(4080, 3072)), photo(QSize(3072, 4080))));
    }

    void usesExifOrientationForFrameShape()
    {
        QVERIFY(matches(photo(QSize(4080, 3072), 6), photo(QSize(3072, 4080), 1)));
        QVERIFY(!matches(photo(QSize(4080, 3072), 6), photo(QSize(4080, 3072), 1)));
    }

    void splitsSquareFromLandscape()
    {
        QVERIFY(!matches(photo(QSize(3000, 3000)), photo(QSize(4000, 3000))));
        QVERIFY(matches(photo(QSize(3000, 3000)), photo(QSize(3050, 3000))));
        QVERIFY(matches(photo(QSize(3000, 3000)), photo(QSize(3000, 3050))));
    }

    void usesSquareTolerance()
    {
        GroupingParameters parameters;
        parameters.squareTolerancePercent = 0;
        QVERIFY(!matches(photo(QSize(3000, 3000)), photo(QSize(3050, 3000)), parameters));
        parameters.squareTolerancePercent = 20;
        QVERIFY(matches(photo(QSize(3000, 3000)), photo(QSize(3500, 3000)), parameters));
        QVERIFY(!matches(photo(QSize(3000, 3000)), photo(QSize(4000, 3000)), parameters));
    }

    void ignoresOrientationWhenDisabledOrUnknown()
    {
        GroupingParameters parameters;
        parameters.splitsByOrientation = false;
        QVERIFY(matches(photo(QSize(4080, 3072)), photo(QSize(3072, 4080)), parameters));
        QVERIFY(matches(photo(QSize()), photo(QSize(3072, 4080))));
    }

    void splitsDifferentCamerasAndLenses()
    {
        PhotoRecord otherCamera = photo();
        otherCamera.metadata.cameraModel = "Pixel 8";
        PhotoRecord otherLens = photo();
        otherLens.metadata.lensModel = "Pixel 7 Pro back camera 19.0mm f/3.5";
        QVERIFY(!matches(photo(), otherCamera));
        QVERIFY(!matches(photo(), otherLens));

        GroupingParameters withoutCamera;
        withoutCamera.splitsByCamera = false;
        QVERIFY(matches(photo(), otherCamera, withoutCamera));
        QVERIFY(!matches(photo(), otherLens, withoutCamera));

        GroupingParameters withoutLens;
        withoutLens.splitsByLens = false;
        QVERIFY(matches(photo(), otherLens, withoutLens));
        QVERIFY(!matches(photo(), otherCamera, withoutLens));
    }

    void ignoresMissingLens()
    {
        PhotoRecord withoutLens = photo();
        withoutLens.metadata.lensModel.clear();
        QVERIFY(matches(photo(), withoutLens));
    }

    void splitsDifferentZoom()
    {
        QVERIFY(matches(zoomed(24, 1.0), zoomed(28, 1.0)));
        QVERIFY(!matches(zoomed(24, 1.0), zoomed(48, 1.0)));
        QVERIFY(!matches(zoomed(24, 1.0), zoomed(24, 2.0)));
    }

    void comparesFramingAcrossDigitalZoom()
    {
        QVERIFY(matches(zoomed(24, 2.0), zoomed(48, 1.0)));
        QVERIFY(matches(zoomed(24, std::nullopt), zoomed(24, 1.0)));
    }

    void usesZoomRatioThreshold()
    {
        GroupingParameters parameters;
        parameters.maximumZoomRatio = 2.5;
        QVERIFY(matches(zoomed(24, 1.0), zoomed(48, 1.0), parameters));
    }

    void ignoresZoomWhenDisabled()
    {
        GroupingParameters parameters;
        parameters.splitsByZoom = false;
        QVERIFY(matches(zoomed(24, 1.0), zoomed(117, 1.0), parameters));
    }

    void comparesRealFocalLengthsOnlyOnTheSameCamera()
    {
        PhotoRecord wide = photo();
        wide.metadata.focalLengthMillimeters = 24.0;
        PhotoRecord tele = photo();
        tele.metadata.focalLengthMillimeters = 70.0;
        QVERIFY(!matches(wide, tele));

        tele.metadata.cameraModel = "Other";
        GroupingParameters parameters;
        parameters.splitsByCamera = false;
        QVERIFY(matches(wide, tele, parameters));
    }

    void splitsDifferentColors()
    {
        QVERIFY(matches(colored(QColor(220, 20, 20)), colored(QColor(220, 30, 20))));
        QVERIFY(!matches(colored(QColor(220, 20, 20)), colored(QColor(20, 20, 220))));
        QVERIFY(matches(colored(QColor(220, 20, 20)), photo()));

        GroupingParameters parameters;
        parameters.splitsByColorDifference = false;
        QVERIFY(matches(colored(QColor(220, 20, 20)), colored(QColor(20, 20, 220)), parameters));
    }

    void splitsDifferentStructure()
    {
        PhotoRecord first = photo();
        first.perceptualHash = 0;
        PhotoRecord second = photo();
        second.perceptualHash = ~quint64(0);
        QVERIFY(!matches(first, second));

        GroupingParameters parameters;
        parameters.splitsByHashDistance = false;
        QVERIFY(matches(first, second, parameters));
    }

    void splitsDistantPositions()
    {
        PhotoRecord here = photo();
        here.metadata.position = GeoPosition{35.0, 135.0};
        PhotoRecord farAway = photo();
        farAway.metadata.position = GeoPosition{35.001, 135.0};
        QVERIFY(!matches(here, farAway));

        GroupingParameters parameters;
        parameters.splitsByDistance = false;
        QVERIFY(matches(here, farAway, parameters));
    }
};

QTEST_GUILESS_MAIN(PhotoMatcherTest)
#include "PhotoMatcherTest.moc"
