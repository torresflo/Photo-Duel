#include "culling/BestPhotoPicker.h"

#include <QTest>

class BestPhotoPickerTest : public QObject
{
    Q_OBJECT

private:
    QList<PhotoRecord> photos(const QList<std::optional<double>>& scores) const
    {
        QList<PhotoRecord> result;
        for (const std::optional<double>& score : scores) {
            PhotoRecord photo;
            photo.sharpness = score;
            result.append(photo);
        }
        return result;
    }

private slots:
    void picksTheSharpestPhoto()
    {
        const QList<PhotoRecord> scored = photos({10.0, 30.0, 20.0, 99.0});
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1, 2}), qsizetype(1));
    }

    void firstWinsATie()
    {
        const QList<PhotoRecord> scored = photos({30.0, 30.0});
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}), qsizetype(0));
    }

    void noSuggestionUntilEveryPhotoIsScored()
    {
        const QList<PhotoRecord> partial = photos({10.0, std::nullopt});
        QVERIFY(!BestPhotoPicker::bestPhoto(partial, {0, 1}));
        QVERIFY(!BestPhotoPicker::relativeSharpness(partial, {0, 1}, 0));
        QVERIFY(!BestPhotoPicker::bestPhoto(partial, {}));
    }

    void relativeSharpnessIsAFractionOfTheBest()
    {
        const QList<PhotoRecord> scored = photos({10.0, 40.0});
        QCOMPARE(*BestPhotoPicker::relativeSharpness(scored, {0, 1}, 0), 0.25);
        QCOMPARE(*BestPhotoPicker::relativeSharpness(scored, {0, 1}, 1), 1.0);
    }

    void noRelativeSharpnessForFlatGroup()
    {
        const QList<PhotoRecord> flat = photos({0.0, 0.0});
        QVERIFY(!BestPhotoPicker::relativeSharpness(flat, {0, 1}, 0));
    }
};

QTEST_GUILESS_MAIN(BestPhotoPickerTest)
#include "BestPhotoPickerTest.moc"
