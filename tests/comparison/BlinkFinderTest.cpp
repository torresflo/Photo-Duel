#include "comparison/BlinkFinder.h"

#include <QTest>

class BlinkFinderTest : public QObject
{
    Q_OBJECT

private:
    PhotoRecord photo(const QList<double>& opennesses) const
    {
        PhotoRecord record;
        record.sharpness = 10.0;
        record.faces = FaceAnalysis();
        for (qsizetype index = 0; index < opennesses.size(); ++index)
            record.faces->faces.append(FaceRegion{QRectF(0.1 + index * 0.4, 0.2, 0.2, 0.3), 1.0, opennesses[index], 0.6, 0.02});
        return record;
    }

    const FaceParameters m_flagging{.flagsClosedEyes = true};

private slots:
    void findsEyesOpenedBelowTheThreshold()
    {
        const QList<PhotoRecord> photos{photo({0.30}), photo({0.05}), photo({0.12})};
        QCOMPARE(BlinkFinder::photosWithClosedEyes(photos, {0, 1, 2}, m_flagging), QSet<qsizetype>{1});
    }

    void thresholdIsAShareOfTheEyeWidth()
    {
        const QList<PhotoRecord> photos{photo({0.12})};
        FaceParameters wider = m_flagging;
        wider.closedEyesOpeningPercent = 15;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0}, m_flagging).isEmpty());
        QCOMPARE(BlinkFinder::photosWithClosedEyes(photos, {0}, wider), QSet<qsizetype>{0});
    }

    void oneClosedFaceFlagsThePhoto()
    {
        const QList<PhotoRecord> photos{photo({0.30, 0.04}), photo({0.30, 0.28})};
        QCOMPARE(BlinkFinder::photosWithClosedEyes(photos, {0, 1}, m_flagging), QSet<qsizetype>{0});
    }

    void ignoresEyesHiddenBehindSunglasses()
    {
        QList<PhotoRecord> photos{photo({0.05}), photo({0.05})};
        photos[0].faces->faces.first().eyeBrightness = 0.2;
        photos[1].faces->faces.first().eyeTint = 0.3;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}, m_flagging).isEmpty());
    }

    void nothingIsFlaggedByDefaultOrWithoutAnalysis()
    {
        const QList<PhotoRecord> photos{photo({0.05})};
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0}, FaceParameters{}).isEmpty());
        FaceParameters notAnalyzed = m_flagging;
        notAnalyzed.analyzesFaces = false;
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0}, notAnalyzed).isEmpty());
    }

    void photosWithoutFacesAreNeverClosed()
    {
        QList<PhotoRecord> photos{photo({})};
        photos.append(PhotoRecord());
        QVERIFY(BlinkFinder::photosWithClosedEyes(photos, {0, 1}, m_flagging).isEmpty());
    }
};

QTEST_GUILESS_MAIN(BlinkFinderTest)
#include "BlinkFinderTest.moc"
