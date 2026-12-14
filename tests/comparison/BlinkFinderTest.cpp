#include "comparison/BlinkFinder.h"

#include <QTest>

class BlinkFinderTest : public QObject
{
    Q_OBJECT

private:
    PhotoRecord photo(const QList<std::pair<QRectF, double>>& faces) const
    {
        PhotoRecord record;
        record.sharpness = 10.0;
        record.faces = FaceAnalysis();
        for (const auto& [box, openness] : faces)
            record.faces->faces.append(FaceRegion{box, 1.0, openness, 0.6, 0.02});
        return record;
    }

    const QRectF m_left{0.1, 0.2, 0.2, 0.3};
    const QRectF m_right{0.6, 0.2, 0.2, 0.3};

private slots:
    void findsEyesClosedInOnePhotoOfTheBurst()
    {
        const QList<PhotoRecord> photos{photo({{m_left, 0.28}}), photo({{m_left, 0.11}}), photo({{m_left, 0.30}})};
        QCOMPARE(BlinkFinder::photosWithClosedEyes(photos, {0, 1, 2}), QSet<qsizetype>{1});
    }

    void ignoresEyesNarrowInEveryPhoto()
    {
        const QList<PhotoRecord> photos{photo({{m_left, 0.12}}), photo({{m_left, 0.11}}), photo({{m_left, 0.13}})};
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1, 2}).isEmpty());
    }

    void ignoresSmallDifferencesBetweenOpenEyes()
    {
        const QList<PhotoRecord> photos{photo({{m_left, 0.36}}), photo({{m_left, 0.22}})};
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}).isEmpty());
    }

    void comparesEachFaceWithItself()
    {
        // The left face is always narrow, the right one blinks in the second photo.
        const QList<PhotoRecord> photos{photo({{m_left, 0.12}, {m_right, 0.30}}),
                                        photo({{m_left, 0.12}, {m_right, 0.10}})};
        QCOMPARE(BlinkFinder::photosWithClosedEyes(photos, {0, 1}), QSet<qsizetype>{1});
    }

    void ignoresEyesHiddenBehindSunglasses()
    {
        QList<PhotoRecord> photos{photo({{m_left, 0.30}}), photo({{m_left, 0.12}}), photo({{m_left, 0.12}})};
        photos[1].faces->faces.first().eyeBrightness = 0.2;
        photos[2].faces->faces.first().eyeTint = 0.3;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1, 2}).isEmpty());
    }

    void hiddenEyesAreNotTheReference()
    {
        QList<PhotoRecord> photos{photo({{m_left, 0.30}}), photo({{m_left, 0.15}})};
        photos[0].faces->faces.first().eyeTint = 0.3;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}).isEmpty());
    }

    void openingPercentSetsHowNarrowIsClosed()
    {
        const QList<PhotoRecord> photos{photo({{m_left, 0.30}}), photo({{m_left, 0.18}})};
        QCOMPARE(BlinkFinder::photosWithClosedEyes(photos, {0, 1}), QSet<qsizetype>{1});
        FaceParameters stricter;
        stricter.closedEyesOpeningPercent = 55;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}, stricter).isEmpty());
    }

    void nothingIsFlaggedWhenTurnedOff()
    {
        const QList<PhotoRecord> photos{photo({{m_left, 0.30}}), photo({{m_left, 0.05}})};
        FaceParameters notFlagged;
        notFlagged.flagsClosedEyes = false;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}, notFlagged).isEmpty());
        FaceParameters notAnalyzed;
        notAnalyzed.analyzesFaces = false;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}, notAnalyzed).isEmpty());
    }

    void photosWithoutFacesAreNeverClosed()
    {
        QList<PhotoRecord> photos{photo({}), photo({{m_left, 0.05}})};
        photos.append(PhotoRecord());
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1, 2}).isEmpty());
    }
};

QTEST_GUILESS_MAIN(BlinkFinderTest)
#include "BlinkFinderTest.moc"
