#include "grouping/GeoDistance.h"

#include <QTest>

class GeoDistanceTest : public QObject
{
    Q_OBJECT

private slots:
    void zeroForSamePosition()
    {
        const GeoPosition kyoto{35.0116, 135.7681};
        QCOMPARE(GeoDistance::metersBetween(kyoto, kyoto), 0.0);
    }

    void matchesKnownDistance()
    {
        const GeoPosition tokyoStation{35.681236, 139.767125};
        const GeoPosition kyotoStation{34.985849, 135.758767};
        const double meters = GeoDistance::metersBetween(tokyoStation, kyotoStation);
        QVERIFY(meters > 368000.0 && meters < 372000.0);
    }

    void measuresShortDistances()
    {
        const GeoPosition origin{35.0, 135.0};
        const GeoPosition tenMetersNorth{35.0 + 10.0 / 111195.0, 135.0};
        QVERIFY(qAbs(GeoDistance::metersBetween(origin, tenMetersNorth) - 10.0) < 0.05);
    }
};

QTEST_GUILESS_MAIN(GeoDistanceTest)
#include "GeoDistanceTest.moc"
