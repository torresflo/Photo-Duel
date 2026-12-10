#include "imaging/SharpnessEstimator.h"

#include <QPainter>
#include <QRandomGenerator>
#include <QTest>

class SharpnessEstimatorTest : public QObject
{
    Q_OBJECT

private:
    QImage texture(const QSize& size, int seed) const
    {
        QImage image(size, QImage::Format_RGB32);
        QRandomGenerator random(seed);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 0; x < size.width(); ++x) {
                const int gray = random.bounded(256);
                image.setPixel(x, y, qRgb(gray, gray, gray));
            }
        }
        return image;
    }

    QImage blurred(const QImage& image) const
    {
        const QImage small = image.scaled(image.size() / 4, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        return small.scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

private slots:
    void sharpImageScoresHigherThanBlurred()
    {
        const QImage sharp = texture(QSize(400, 300), 1);
        QVERIFY(SharpnessEstimator().score(sharp) > 2 * SharpnessEstimator().score(blurred(sharp)));
    }

    void flatImageScoresZero()
    {
        QImage flat(400, 300, QImage::Format_RGB32);
        flat.fill(Qt::gray);
        QCOMPARE(SharpnessEstimator().score(flat), 0.0);
    }

    void tooSmallImageScoresZero()
    {
        QCOMPARE(SharpnessEstimator().score(texture(QSize(10, 10), 2)), 0.0);
        QCOMPARE(SharpnessEstimator().score(QImage()), 0.0);
    }

    void sharpSubjectOnFlatBackgroundBeatsBlurredScene()
    {
        QImage subject(400, 300, QImage::Format_RGB32);
        subject.fill(Qt::gray);
        QPainter painter(&subject);
        painter.drawImage(QPoint(150, 100), texture(QSize(100, 100), 3));
        painter.end();
        const QImage blurredScene = blurred(texture(QSize(400, 300), 4));

        QVERIFY(SharpnessEstimator().score(subject) > SharpnessEstimator().score(blurredScene));
    }

    void tilesCoverTheImage()
    {
        QCOMPARE(SharpnessEstimator().tileVariances(texture(QSize(400, 300), 5)).size(), 48);
    }
};

QTEST_GUILESS_MAIN(SharpnessEstimatorTest)
#include "SharpnessEstimatorTest.moc"
