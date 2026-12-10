#include "loading/PhotoImageLoader.h"

#include <QTemporaryDir>
#include <QTest>

class PhotoImageLoaderTest : public QObject
{
    Q_OBJECT

private:
    QImage twoColorImage() const
    {
        QImage image(2, 1, QImage::Format_RGB32);
        image.setPixel(0, 0, qRgb(255, 0, 0));
        image.setPixel(1, 0, qRgb(0, 0, 255));
        return image;
    }

private slots:
    void appliesExifOrientation_data()
    {
        QTest::addColumn<int>("orientation");
        QTest::addColumn<QSize>("expectedSize");
        QTest::addColumn<QPoint>("redPixel");
        QTest::newRow("1 normal") << 1 << QSize(2, 1) << QPoint(0, 0);
        QTest::newRow("2 mirrored") << 2 << QSize(2, 1) << QPoint(1, 0);
        QTest::newRow("3 rotated 180") << 3 << QSize(2, 1) << QPoint(1, 0);
        QTest::newRow("4 flipped") << 4 << QSize(2, 1) << QPoint(0, 0);
        QTest::newRow("5 transposed") << 5 << QSize(1, 2) << QPoint(0, 0);
        QTest::newRow("6 rotated 90 clockwise") << 6 << QSize(1, 2) << QPoint(0, 0);
        QTest::newRow("7 transversed") << 7 << QSize(1, 2) << QPoint(0, 1);
        QTest::newRow("8 rotated 270 clockwise") << 8 << QSize(1, 2) << QPoint(0, 1);
    }

    void appliesExifOrientation()
    {
        QFETCH(int, orientation);
        QFETCH(QSize, expectedSize);
        QFETCH(QPoint, redPixel);

        const QImage oriented = PhotoImageLoader().applyOrientation(twoColorImage(), orientation);

        QCOMPARE(oriented.size(), expectedSize);
        QCOMPARE(oriented.pixelColor(redPixel), QColor(Qt::red));
    }

    void decodesScaledToBoundingSize()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath("large.jpg");
        QImage large(1600, 1200, QImage::Format_RGB32);
        large.fill(Qt::darkGreen);
        QVERIFY(large.save(path, "JPG"));

        const QImage thumbnail = PhotoImageLoader().decodeScaled(path, QSize(400, 400));

        QCOMPARE(thumbnail.size(), QSize(400, 300));
    }
};

QTEST_GUILESS_MAIN(PhotoImageLoaderTest)
#include "PhotoImageLoaderTest.moc"
