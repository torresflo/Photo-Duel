#include "comparison/ComparisonSelection.h"
#include "culling/CullingSession.h"
#include "culling/DecisionStore.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class ComparisonSelectionTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;
    QList<PhotoRecord> m_photos;
    std::unique_ptr<CullingSession> m_session;

    void scoreSharpness(const QList<double>& scores)
    {
        for (qsizetype photoIndex = 0; photoIndex < scores.size(); ++photoIndex)
            m_photos[photoIndex].sharpness = scores[photoIndex];
    }

private slots:
    void init()
    {
        QVERIFY(m_directory.isValid());
        m_session.reset();
        QFile::remove(FolderDatabase::filePath(m_directory.path(), DecisionStore::fileName));
        m_photos.clear();
        for (const QString& fileName : QStringList{"a.jpg", "b.jpg", "c.jpg", "d.jpg"}) {
            PhotoRecord photo;
            photo.file.path = QDir(m_directory.path()).filePath(fileName);
            m_photos.append(photo);
        }
        m_session = std::make_unique<CullingSession>();
        m_session->open(m_directory.path(), m_photos);
    }

    void anEmptyGroupHasNoCurrentPhoto()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({});
        selection.selectNext();
        QVERIFY(!selection.currentPhotoIndex());
        QVERIFY(!selection.championPhotoIndex());
    }

    void aGroupStartsOnItsFirstPhoto()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({1, 2, 3});
        QCOMPARE(selection.viewMode(), ViewMode::Grid);
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(1));
        QVERIFY(!selection.championPhotoIndex());
    }

    void nextAndPreviousWrapAroundOutsideDuel()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.selectPrevious();
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(2));
        selection.selectNext();
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(0));
    }

    void duelStartsWithTheSuggestedPhotoAsChampion()
    {
        scoreSharpness({10.0, 20.0, 30.0});
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Duel);
        QCOMPARE(selection.championPhotoIndex(), qsizetype(2));
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(0));
        QVERIFY(selection.hasChallenger());
    }

    void aSmallGroupIsShownAsAGridWhileDuelStaysChosen()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Duel);
        selection.setGroup({0, 1});
        QVERIFY(!selection.canDuel());
        QCOMPARE(selection.viewMode(), ViewMode::Grid);
        QCOMPARE(selection.viewModeFor(3), ViewMode::Duel);
        selection.setGroup({0, 1, 2});
        QCOMPARE(selection.viewMode(), ViewMode::Duel);
    }

    void duelCannotBeChosenForASmallGroup()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1});
        selection.setViewMode(ViewMode::Duel);
        selection.setGroup({0, 1, 2});
        QCOMPARE(selection.viewMode(), ViewMode::Grid);
    }

    void lockingMakesTheCurrentPhotoTheChampion()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2, 3});
        selection.selectPhoto(2);
        selection.lockCurrentPhoto();
        QCOMPARE(selection.viewMode(), ViewMode::Duel);
        QCOMPARE(selection.championPhotoIndex(), qsizetype(2));
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(3));
    }

    void lockingInDuelSwapsTheChampionAndTheChallenger()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2, 3});
        selection.setViewMode(ViewMode::Duel);
        selection.selectPhoto(3);
        selection.lockCurrentPhoto();
        QCOMPARE(selection.championPhotoIndex(), qsizetype(3));
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(0));
    }

    void duelNavigationSkipsRejectedPhotos()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2, 3});
        selection.setViewMode(ViewMode::Duel);
        m_session->setDecisions({{2, Decision::Reject}});
        selection.selectPhoto(1);
        selection.selectNext();
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(3));
    }

    void selectingTheChampionInDuelKeepsTheChallenger()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Duel);
        selection.selectPhoto(2);
        selection.selectPhoto(0);
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(2));
    }

    void theChampionBecomesCurrentWhenNoChallengerIsLeft()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Duel);
        m_session->setDecisions({{1, Decision::Reject}, {2, Decision::Reject}});
        selection.keepChallengerValid();
        QVERIFY(!selection.hasChallenger());
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(0));
    }

    void blinkingInSingleDisplaysTheNextPhotoWithoutSelectingIt()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Single);
        selection.selectPhoto(2);
        selection.setBlinking(true);
        QCOMPARE(selection.displayedPosition(2), qsizetype(0));
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(2));
        selection.setBlinking(false);
        QCOMPARE(selection.displayedPosition(2), qsizetype(2));
    }

    void blinkingInDuelSwapsTheChampionAndTheChallenger()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Duel);
        selection.selectPhoto(2);
        selection.setBlinking(true);
        QCOMPARE(selection.displayedPosition(0), qsizetype(2));
        QCOMPARE(selection.displayedPosition(2), qsizetype(0));
        QCOMPARE(selection.championPhotoIndex(), qsizetype(0));
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(2));
    }

    void blinkingInTheGridSwapsTheCurrentPhotoAndTheNextOne()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2, 3});
        selection.selectPhoto(1);
        selection.setBlinking(true);
        QCOMPARE(selection.displayedPosition(0), qsizetype(0));
        QCOMPARE(selection.displayedPosition(1), qsizetype(2));
        QCOMPARE(selection.displayedPosition(2), qsizetype(1));
        QCOMPARE(selection.displayedPosition(3), qsizetype(3));
        QCOMPARE(selection.currentPhotoIndex(), qsizetype(1));
    }

    void aNewGroupStopsBlinking()
    {
        ComparisonSelection selection(m_photos, *m_session);
        selection.setGroup({0, 1, 2});
        selection.setViewMode(ViewMode::Single);
        selection.setBlinking(true);
        selection.setGroup({1, 2, 3});
        QCOMPARE(selection.displayedPosition(0), qsizetype(0));
    }
};

QTEST_GUILESS_MAIN(ComparisonSelectionTest)
#include "ComparisonSelectionTest.moc"
