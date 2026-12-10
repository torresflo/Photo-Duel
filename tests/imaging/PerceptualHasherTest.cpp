#include "imaging/PerceptualHasher.h"

#include <QPainter>
#include <QRandomGenerator>
#include <QTest>

class PerceptualHasherTest : public QObject
{
    Q_OBJECT

private:
    QImage scene(int seed) const
    {
        QImage image(640, 480, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        QRandomGenerator random(seed);
        for (int shape = 0; shape < 12; ++shape) {
            painter.setBrush(QColor::fromRgb(random.generate()));
            painter.drawEllipse(random.bounded(600), random.bounded(440), 40 + random.bounded(200), 40 + random.bounded(200));
        }
        return image;
    }

    QImage brightened(const QImage& image) const
    {
        QImage result = image.copy();
        QPainter painter(&result);
        painter.fillRect(result.rect(), QColor(255, 255, 255, 40));
        return result;
    }

private slots:
    void identicalImagesHaveZeroDistance()
    {
        const PerceptualHasher hasher;
        QCOMPARE(PerceptualHasher::distance(hasher.hash(scene(1)), hasher.hash(scene(1))), 0);
    }

    void robustToResizeAndBrightness()
    {
        const PerceptualHasher hasher;
        const QImage original = scene(1);
        const QImage resized = original.scaled(320, 240, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

        QVERIFY(PerceptualHasher::distance(hasher.hash(original), hasher.hash(resized)) <= 4);
        QVERIFY(PerceptualHasher::distance(hasher.hash(original), hasher.hash(brightened(original))) <= 6);
    }

    void differentScenesAreFarApart()
    {
        const PerceptualHasher hasher;
        for (int seed = 2; seed < 8; ++seed)
            QVERIFY(PerceptualHasher::distance(hasher.hash(scene(1)), hasher.hash(scene(seed))) > 16);
    }

    void nullImageHashesToZero()
    {
        QCOMPARE(PerceptualHasher().hash(QImage()), quint64(0));
    }
};

QTEST_GUILESS_MAIN(PerceptualHasherTest)
#include "PerceptualHasherTest.moc"
