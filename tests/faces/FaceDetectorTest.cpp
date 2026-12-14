#include "faces/FaceAnalyzer.h"
#include "faces/FaceDetector.h"

#include <QRandomGenerator>
#include <QTest>

class FaceDetectorTest : public QObject
{
    Q_OBJECT

private:
    DetectedFace face(const QRectF& box) const
    {
        DetectedFace detected;
        detected.box = box;
        detected.eyes = {QPointF(box.left() + box.width() * 0.3, box.top() + box.height() * 0.4),
                         QPointF(box.left() + box.width() * 0.7, box.top() + box.height() * 0.4)};
        detected.confidence = 0.9;
        return detected;
    }

private slots:
    void loadsTheEmbeddedModel()
    {
        QVERIFY(FaceDetector().isValid());
        QVERIFY(FaceAnalyzer().isValid());
    }

    void findsNoFaceInFlatOrNoisyImage()
    {
        QImage flat(800, 600, QImage::Format_RGB32);
        flat.fill(Qt::gray);
        QImage noise(800, 600, QImage::Format_RGB32);
        QRandomGenerator random(1);
        for (int y = 0; y < noise.height(); ++y) {
            for (int x = 0; x < noise.width(); ++x)
                noise.setPixel(x, y, random.generate() | 0xff000000);
        }

        const FaceDetector detector;
        QVERIFY(detector.detect(flat).isEmpty());
        QVERIFY(detector.detect(noise).isEmpty());
        QVERIFY(detector.detect(QImage()).isEmpty());
    }

    void keepsMainFacesFromLeftToRight()
    {
        const QList<DetectedFace> faces = FaceAnalyzer().mainFaces({
            face(QRectF(0.6, 0.2, 0.20, 0.25)),
            face(QRectF(0.1, 0.2, 0.15, 0.20)),
            face(QRectF(0.4, 0.6, 0.05, 0.06)),
            face(QRectF(0.9, 0.9, 0.02, 0.02)),
        });

        QCOMPARE(faces.size(), 2);
        QCOMPARE(faces[0].box.left(), 0.1);
        QCOMPARE(faces[1].box.left(), 0.6);
    }

    void keepsAtMostFiveFaces()
    {
        QList<DetectedFace> crowd;
        for (int index = 0; index < 8; ++index)
            crowd.append(face(QRectF(index * 0.12, 0.3, 0.1, 0.12)));

        QCOMPARE(FaceAnalyzer().mainFaces(crowd).size(), FaceAnalyzer::maximumFaceCount);
    }

    void eyeBandSurroundsBothEyes()
    {
        const DetectedFace detected = face(QRectF(0.4, 0.2, 0.2, 0.3));
        const QRectF band = FaceAnalyzer().eyeBand(detected, QSizeF(1000, 1000));

        QVERIFY(band.contains(detected.eyes[0]));
        QVERIFY(band.contains(detected.eyes[1]));
        QVERIFY(band.width() > band.height());
        QVERIFY(QRectF(0, 0, 1, 1).contains(band));
    }

    void eyeBandStaysInsideThePhoto()
    {
        const QRectF band = FaceAnalyzer().eyeBand(face(QRectF(-0.05, -0.1, 0.2, 0.3)), QSizeF(1200, 800));

        QVERIFY(QRectF(0, 0, 1, 1).contains(band));
        QVERIFY(!band.isEmpty());
    }
};

QTEST_GUILESS_MAIN(FaceDetectorTest)
#include "FaceDetectorTest.moc"
