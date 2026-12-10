#include "grouping/PhotoGrouper.h"

#include <QTest>
#include <QTimeZone>

class PhotoGrouperTest : public QObject
{
    Q_OBJECT

private:
    const QDateTime m_origin = QDateTime(QDate(2026, 9, 18), QTime(12, 0), QTimeZone::UTC);
    const GroupingParameters m_parameters{
        .maximumTimeGapMilliseconds = 3000, .maximumDistanceMeters = 30.0, .maximumHashDistance = 12};

    PhotoRecord photoAt(qint64 milliseconds, std::optional<GeoPosition> position = std::nullopt) const
    {
        PhotoRecord photo;
        photo.metadata.captureTime = m_origin.addMSecs(milliseconds);
        photo.metadata.position = position;
        return photo;
    }

    PhotoRecord photoShaped(qint64 milliseconds, const QSize& pixelSize) const
    {
        PhotoRecord photo = photoAt(milliseconds);
        photo.metadata.pixelSize = pixelSize;
        return photo;
    }

    PhotoRecord photoWithHash(qint64 milliseconds, quint64 perceptualHash) const
    {
        PhotoRecord photo = photoAt(milliseconds);
        photo.perceptualHash = perceptualHash;
        return photo;
    }

    QList<QList<qsizetype>> groupIndexes(const QList<PhotoRecord>& photos,
                                         const QList<QList<qsizetype>>& exactDuplicates = {}) const
    {
        return groupIndexes(m_parameters, photos, exactDuplicates);
    }

    QList<QList<qsizetype>> groupIndexes(const GroupingParameters& parameters, const QList<PhotoRecord>& photos,
                                         const QList<QList<qsizetype>>& exactDuplicates = {}) const
    {
        QList<QList<qsizetype>> result;
        for (const PhotoGroup& group : PhotoGrouper(parameters).group(photos, exactDuplicates))
            result.append(group.photoIndexes);
        return result;
    }

private slots:
    void groupsConsecutivePhotosWithinTimeGap()
    {
        const QList<PhotoRecord> photos{photoAt(0), photoAt(1000), photoAt(3500), photoAt(60000), photoAt(61000)};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{0, 1, 2}, {3, 4}}));
    }

    void sortsPhotosChronologically()
    {
        const QList<PhotoRecord> photos{photoAt(61000), photoAt(1000), photoAt(60000), photoAt(0)};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{3, 1}, {2, 0}}));
    }

    void omitsSingletons()
    {
        const QList<PhotoRecord> photos{photoAt(0), photoAt(10000), photoAt(20000)};
        QVERIFY(groupIndexes(photos).isEmpty());
    }

    void splitsWhenPositionsAreFarApart()
    {
        const GeoPosition here{35.0, 135.0};
        const GeoPosition farAway{35.001, 135.0};
        const QList<PhotoRecord> photos{photoAt(0, here), photoAt(1000, here), photoAt(2000, farAway), photoAt(2500, farAway)};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{0, 1}, {2, 3}}));
    }

    void ignoresMissingPositions()
    {
        const QList<PhotoRecord> photos{photoAt(0, GeoPosition{35.0, 135.0}), photoAt(1000)};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{0, 1}}));
    }

    void mergesExactDuplicatesRegardlessOfTime()
    {
        const QList<PhotoRecord> photos{photoAt(0), photoAt(100000), photoAt(500000)};
        QCOMPARE(groupIndexes(photos, {{0, 2}}), (QList<QList<qsizetype>>{{0, 2}}));
    }

    void ignoresExactDuplicatesWhenDisabled()
    {
        GroupingParameters parameters = m_parameters;
        parameters.groupsExactDuplicates = false;
        const QList<PhotoRecord> photos{photoAt(0), photoAt(100000), photoAt(500000)};
        QVERIFY(groupIndexes(parameters, photos, {{0, 2}}).isEmpty());
    }

    void splitsWhenPhotosLookDifferent()
    {
        const quint64 scene = 0x00FF00FF00FF00FFULL;
        const quint64 sameSceneSlightlyChanged = scene ^ 0x0000000000000F0FULL;
        const quint64 otherScene = ~scene;
        const QList<PhotoRecord> photos{photoWithHash(0, scene), photoWithHash(1000, sameSceneSlightlyChanged),
                                        photoWithHash(2000, otherScene), photoWithHash(2500, otherScene)};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{0, 1}, {2, 3}}));
    }

    void groupsInterleavedSeriesSeparately()
    {
        const QSize landscape(4000, 3000);
        const QSize portrait(3000, 4000);
        const QList<PhotoRecord> photos{photoShaped(0, landscape), photoShaped(500, portrait),
                                        photoShaped(1000, landscape), photoShaped(1500, portrait),
                                        photoShaped(2000, landscape)};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{0, 2, 4}, {1, 3}}));
    }

    void comparesOnlyPreviousPhotoWhenWindowDisabled()
    {
        GroupingParameters parameters = m_parameters;
        parameters.comparesWholeTimeWindow = false;
        const QSize landscape(4000, 3000);
        const QSize portrait(3000, 4000);
        const QList<PhotoRecord> photos{photoShaped(0, landscape), photoShaped(500, portrait),
                                        photoShaped(1000, landscape), photoShaped(1500, landscape)};
        QCOMPARE(groupIndexes(parameters, photos), (QList<QList<qsizetype>>{{2, 3}}));
    }

    void linksOnlyWithinTimeGap()
    {
        const QSize landscape(4000, 3000);
        const QSize portrait(3000, 4000);
        const QList<PhotoRecord> photos{photoShaped(0, landscape), photoShaped(2000, portrait),
                                        photoShaped(3500, landscape)};
        QVERIFY(groupIndexes(photos).isEmpty());
    }

    void ignoresMissingHashes()
    {
        const QList<PhotoRecord> photos{photoWithHash(0, 0), photoAt(1000), photoWithHash(2000, ~quint64(0))};
        QCOMPARE(groupIndexes(photos), (QList<QList<qsizetype>>{{0, 1, 2}}));
    }

    void groupsOnlySelectedPhotos()
    {
        const QList<PhotoRecord> photos{photoAt(0), photoAt(1000), photoAt(2000), photoAt(3000)};
        const QList<PhotoGroup> groups = PhotoGrouper(m_parameters).group(photos, {3, 1, 2}, {{0, 3}});

        QCOMPARE(groups.size(), 1);
        QCOMPARE(groups.first().photoIndexes, (QList<qsizetype>{1, 2, 3}));
    }

    void fallsBackToFileModificationTime()
    {
        PhotoRecord first;
        first.file.lastModified = m_origin;
        PhotoRecord second;
        second.file.lastModified = m_origin.addMSecs(500);
        QCOMPARE(groupIndexes({first, second}), (QList<QList<qsizetype>>{{0, 1}}));
    }
};

QTEST_GUILESS_MAIN(PhotoGrouperTest)
#include "PhotoGrouperTest.moc"
