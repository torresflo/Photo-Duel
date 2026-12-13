#include "comparison/ChallengerCycle.h"

#include <QTest>

class ChallengerCycleTest : public QObject
{
    Q_OBJECT

private:
    static constexpr Decision undecided = Decision::Undecided;
    static constexpr Decision keep = Decision::Keep;
    static constexpr Decision reject = Decision::Reject;

private slots:
    void nextSkipsTheChampionAndRejectedPhotos()
    {
        const ChallengerCycle cycle({undecided, undecided, reject, undecided}, 1);
        QCOMPARE(cycle.next(0), qsizetype(3));
    }

    void keptPhotosStayChallengers()
    {
        const ChallengerCycle cycle({undecided, keep, undecided}, 0);
        QCOMPARE(cycle.next(2), qsizetype(1));
    }

    void nextWrapsAround()
    {
        const ChallengerCycle cycle({undecided, undecided, undecided}, 1);
        QCOMPARE(cycle.next(2), qsizetype(0));
    }

    void previousGoesBackwardAndWrapsAround()
    {
        const ChallengerCycle cycle({undecided, reject, undecided, undecided}, 3);
        QCOMPARE(cycle.previous(2), qsizetype(0));
        QCOMPARE(cycle.previous(0), qsizetype(2));
    }

    void firstFromKeepsAValidPosition()
    {
        const ChallengerCycle cycle({undecided, undecided, undecided}, 0);
        QCOMPARE(cycle.firstFrom(2), qsizetype(2));
    }

    void firstFromMovesPastTheChampionOrARejectedPhoto()
    {
        const ChallengerCycle cycle({undecided, reject, undecided}, 0);
        QCOMPARE(cycle.firstFrom(0), qsizetype(2));
        QCOMPARE(cycle.firstFrom(1), qsizetype(2));
    }

    void aSingleChallengerIsItsOwnNext()
    {
        const ChallengerCycle cycle({undecided, reject, undecided}, 0);
        QCOMPARE(cycle.next(2), qsizetype(2));
        QCOMPARE(cycle.previous(2), qsizetype(2));
    }

    void noChallengerWhenEveryOtherPhotoIsRejected()
    {
        const ChallengerCycle cycle({reject, undecided, reject}, 1);
        QVERIFY(!cycle.firstFrom(0));
        QVERIFY(!cycle.next(1));
        QVERIFY(!cycle.previous(1));
    }

    void noChallengerInAnEmptyGroup()
    {
        const ChallengerCycle cycle({}, 0);
        QVERIFY(!cycle.firstFrom(0));
    }
};

QTEST_GUILESS_MAIN(ChallengerCycleTest)
#include "ChallengerCycleTest.moc"
