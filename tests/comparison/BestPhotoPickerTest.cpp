#include "comparison/BestPhotoPicker.h"

#include <QTest>

class BestPhotoPickerTest : public QObject
{
    Q_OBJECT

private:
    const FaceParameters m_flagging{.flagsClosedEyes = true};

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

    QList<PhotoRecord> photosWithFaces(const QList<double>& scores, const QList<std::optional<double>>& faceScores) const
    {
        QList<PhotoRecord> result = photos({scores.cbegin(), scores.cend()});
        for (qsizetype index = 0; index < result.size(); ++index) {
            result[index].faces = FaceAnalysis();
            if (faceScores[index])
                result[index].faces->faces.append(FaceRegion{QRectF(0.4, 0.4, 0.2, 0.2), *faceScores[index], 0.3, 0.6, 0.02});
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
        QVERIFY(!BestPhotoPicker::bestPhoto(partial, {}));
    }

    void relativeSharpnessIsAFractionOfTheBest()
    {
        const QList<PhotoRecord> scored = photos({10.0, 40.0});
        QCOMPARE(*BestPhotoPicker::relativeSharpness(scored[0], scored[1], false), 0.25);
        QCOMPARE(*BestPhotoPicker::relativeSharpness(scored[1], scored[1], false), 1.0);
    }

    void noRelativeSharpnessForAnUnscoredPhoto()
    {
        const QList<PhotoRecord> partial = photos({std::nullopt, 40.0});
        QVERIFY(!BestPhotoPicker::relativeSharpness(partial[0], partial[1], false));
    }

    void noRelativeSharpnessForFlatGroup()
    {
        const QList<PhotoRecord> flat = photos({0.0, 0.0});
        QVERIFY(!BestPhotoPicker::relativeSharpness(flat[0], flat[1], false));
    }

    void facesDecideWhenEveryPhotoShowsOne()
    {
        const QList<PhotoRecord> scored = photosWithFaces({50.0, 10.0}, {1.0, 5.0});
        QVERIFY(BestPhotoPicker::comparesFaces(scored, {0, 1}));
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}), qsizetype(1));
        QCOMPARE(*BestPhotoPicker::relativeSharpness(scored[0], scored[1], true), 0.2);
    }

    void wholeFrameDecidesWhenAPhotoShowsNoFace()
    {
        const QList<PhotoRecord> scored = photosWithFaces({50.0, 10.0}, {1.0, std::nullopt});
        QVERIFY(!BestPhotoPicker::comparesFaces(scored, {0, 1}));
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}), qsizetype(0));
    }

    void wholeFrameDecidesWithoutFaceAnalysis()
    {
        const QList<PhotoRecord> scored = photos({10.0, 20.0});
        QVERIFY(!BestPhotoPicker::comparesFaces(scored, {0, 1}));
        QVERIFY(!BestPhotoPicker::comparesFaces(scored, {}));
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}), qsizetype(1));
    }

    void closedEyesAreNeverSuggested()
    {
        QList<PhotoRecord> scored = photosWithFaces({10.0, 10.0}, {9.0, 5.0});
        scored[0].faces->faces.first().eyeOpenness = 0.05;
        scored[1].faces->faces.first().eyeOpenness = 0.3;
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}, m_flagging), qsizetype(1));
    }

    void sharpestWinsWhenEveryPhotoHasClosedEyes()
    {
        QList<PhotoRecord> scored = photosWithFaces({10.0, 10.0}, {9.0, 5.0});
        scored[0].faces->faces.first().eyeOpenness = 0.05;
        scored[1].faces->faces.first().eyeOpenness = 0.05;
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}, m_flagging), qsizetype(0));
    }

    void wholeFrameDecidesWhenFacesAreNotJudged()
    {
        const QList<PhotoRecord> scored = photosWithFaces({50.0, 10.0}, {1.0, 5.0});
        FaceParameters parameters;
        parameters.judgesSharpnessOnFaces = false;
        QVERIFY(!BestPhotoPicker::comparesFaces(scored, {0, 1}, parameters));
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}, parameters), qsizetype(0));
    }

    void closedEyesAreSuggestedByDefault()
    {
        QList<PhotoRecord> scored = photosWithFaces({10.0, 10.0}, {9.0, 5.0});
        scored[0].faces->faces.first().eyeOpenness = 0.05;
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}), qsizetype(0));
    }

    void storedFacesAreIgnoredWhenAnalysisIsOff()
    {
        QList<PhotoRecord> scored = photosWithFaces({20.0, 10.0}, {1.0, 5.0});
        scored[0].faces->faces.first().eyeOpenness = 0.05;
        FaceParameters parameters = m_flagging;
        parameters.analyzesFaces = false;
        QVERIFY(!BestPhotoPicker::comparesFaces(scored, {0, 1}, parameters));
        QCOMPARE(BestPhotoPicker::bestPhoto(scored, {0, 1}, parameters), qsizetype(0));
    }
};

QTEST_GUILESS_MAIN(BestPhotoPickerTest)
#include "BestPhotoPickerTest.moc"
