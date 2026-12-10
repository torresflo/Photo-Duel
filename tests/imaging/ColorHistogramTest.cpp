#include "imaging/ColorHistogram.h"

#include <QTest>

#include <numeric>

class ColorHistogramTest : public QObject
{
    Q_OBJECT

private:
    QImage filled(const QColor& color) const
    {
        QImage image(64, 48, QImage::Format_RGB32);
        image.fill(color);
        return image;
    }

    QImage halves(const QColor& left, const QColor& right) const
    {
        QImage image = filled(left);
        for (int y = 0; y < image.height(); ++y) {
            for (int x = image.width() / 2; x < image.width(); ++x)
                image.setPixelColor(x, y, right);
        }
        return image;
    }

    int totalWeight(const ColorHistogram& histogram) const
    {
        int total = 0;
        for (int bin = 0; bin < ColorHistogram::binCount; ++bin)
            total += histogram.weight(bin);
        return total;
    }

private slots:
    void identicalImagesHaveNoDifference()
    {
        const QImage image = halves(QColor(200, 40, 30), QColor(30, 90, 200));
        QCOMPARE(ColorHistogram::fromImage(image).differencePercent(ColorHistogram::fromImage(image)), 0);
    }

    void weightsAddUpToTotal()
    {
        const ColorHistogram histogram = ColorHistogram::fromImage(halves(QColor(200, 40, 30), QColor(128, 128, 128)));
        QVERIFY(qAbs(totalWeight(histogram) - ColorHistogram::totalWeight) <= ColorHistogram::binCount);
    }

    void unrelatedColorsAreFullyDifferent()
    {
        const ColorHistogram red = ColorHistogram::fromImage(filled(QColor(220, 20, 20)));
        const ColorHistogram blue = ColorHistogram::fromImage(filled(QColor(20, 20, 220)));
        QCOMPARE(red.differencePercent(blue), 100);
    }

    void grayAndBlackShareTheNeutralBin()
    {
        const ColorHistogram gray = ColorHistogram::fromImage(filled(QColor(128, 128, 128)));
        const ColorHistogram black = ColorHistogram::fromImage(filled(Qt::black));
        QCOMPARE(gray.differencePercent(black), 0);
    }

    void robustToSlightHueShift()
    {
        const ColorHistogram original = ColorHistogram::fromImage(filled(QColor::fromHsvF(0.30f, 0.8f, 0.8f)));
        const ColorHistogram shifted = ColorHistogram::fromImage(filled(QColor::fromHsvF(0.32f, 0.8f, 0.8f)));
        QVERIFY(original.differencePercent(shifted) <= 25);
    }

    void differenceGrowsWithChangedArea()
    {
        const ColorHistogram allRed = ColorHistogram::fromImage(filled(QColor(220, 20, 20)));
        const ColorHistogram halfBlue = ColorHistogram::fromImage(halves(QColor(220, 20, 20), QColor(20, 20, 220)));
        QCOMPARE(allRed.differencePercent(halfBlue), 50);
    }

    void roundTripsThroughBytes()
    {
        const ColorHistogram histogram = ColorHistogram::fromImage(halves(QColor(200, 40, 30), QColor(30, 90, 200)));
        QCOMPARE(ColorHistogram::fromBytes(histogram.toBytes()), std::optional(histogram));
    }

    void rejectsBytesOfWrongSize()
    {
        QVERIFY(!ColorHistogram::fromBytes(QByteArray(7, '\0')).has_value());
    }
};

QTEST_GUILESS_MAIN(ColorHistogramTest)
#include "ColorHistogramTest.moc"
