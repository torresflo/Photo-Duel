#include "loading/PhotoImageLoader.h"

#include <QImageWriter>
#include <QPainter>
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

    QImage quadrantImage() const
    {
        QImage image(400, 200, QImage::Format_RGB32);
        QPainter painter(&image);
        painter.fillRect(0, 0, 200, 100, Qt::red);
        painter.fillRect(200, 0, 200, 100, Qt::green);
        painter.fillRect(0, 100, 200, 100, Qt::blue);
        painter.fillRect(200, 100, 200, 100, Qt::yellow);
        return image;
    }

    bool isCloseColor(const QColor& first, const QColor& second) const
    {
        return qAbs(first.red() - second.red()) < 40 && qAbs(first.green() - second.green()) < 40
            && qAbs(first.blue() - second.blue()) < 40;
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

    void decodesRegionOfOrientedPhoto_data()
    {
        QTest::addColumn<int>("transformation");
        for (int transformation = 0; transformation < 8; ++transformation)
            QTest::addRow("transformation %d", transformation) << transformation;
    }

    void decodesRegionOfOrientedPhoto()
    {
        QFETCH(int, transformation);
        QTemporaryDir directory;
        const QString path = directory.filePath("oriented.jpg");
        QImageWriter writer(path, "JPG");
        writer.setTransformation(QImageIOHandler::Transformations(transformation));
        QVERIFY(writer.write(quadrantImage()));
        const QImage full = PhotoImageLoader().decodeFull(path);
        const bool isQuarterTurned = QImageIOHandler::Transformations(transformation).testFlag(QImageIOHandler::TransformationRotate90);
        QCOMPARE(full.size(), isQuarterTurned ? QSize(200, 400) : QSize(400, 200));

        for (const QRectF& region : {QRectF(0, 0, 0.5, 0.5), QRectF(0.5, 0.5, 0.5, 0.5), QRectF(0.5, 0, 0.5, 0.5)}) {
            const QImage decoded = PhotoImageLoader().decodeRegion(path, region);
            const QRect expected(qRound(region.x() * full.width()), qRound(region.y() * full.height()),
                                 qRound(region.width() * full.width()), qRound(region.height() * full.height()));
            QCOMPARE(decoded.size(), expected.size());
            QVERIFY(isCloseColor(decoded.pixelColor(decoded.rect().center()), full.pixelColor(expected.center())));
        }
    }

    void decodesNoRegionOutsideThePhoto()
    {
        QTemporaryDir directory;
        const QString path = directory.filePath("photo.jpg");
        QVERIFY(quadrantImage().save(path, "JPG"));

        QVERIFY(PhotoImageLoader().decodeRegion(path, QRectF(1.5, 0, 0.5, 0.5)).isNull());
        QVERIFY(PhotoImageLoader().decodeRegion(directory.filePath("missing.jpg"), QRectF(0, 0, 1, 1)).isNull());
    }
};

QTEST_GUILESS_MAIN(PhotoImageLoaderTest)
#include "PhotoImageLoaderTest.moc"
