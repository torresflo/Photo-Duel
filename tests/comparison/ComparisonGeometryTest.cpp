#include "comparison/ComparisonGeometry.h"

#include <QTest>

class ComparisonGeometryTest : public QObject
{
    Q_OBJECT

private:
    const QSizeF m_imageSize{4000, 3000};
    const QRectF m_tile{0, 0, 1000, 750};

private slots:
    void singlePhotoFillsArea()
    {
        const QList<QRect> tiles = ComparisonGeometry::tileRects(1, QRect(0, 0, 800, 600), 4.0 / 3.0, 8);
        QCOMPARE(tiles, QList<QRect>{QRect(0, 0, 800, 600)});
    }

    void twoLandscapePhotosSideBySideOnWideArea()
    {
        const QList<QRect> tiles = ComparisonGeometry::tileRects(2, QRect(0, 0, 1608, 600), 4.0 / 3.0, 8);
        QCOMPARE(tiles, (QList<QRect>{QRect(0, 0, 800, 600), QRect(808, 0, 800, 600)}));
    }

    void prefersSideBySideWhenStackingIsBarelyLarger()
    {
        const QList<QRect> tiles = ComparisonGeometry::tileRects(2, QRect(0, 0, 1100, 850), 4.0 / 3.0, 6);
        QCOMPARE(tiles[0].top(), tiles[1].top());
    }

    void fourPhotosInTwoByTwoGrid()
    {
        const QList<QRect> tiles = ComparisonGeometry::tileRects(4, QRect(0, 0, 1608, 1208), 4.0 / 3.0, 8);
        QCOMPARE(tiles.size(), 4);
        QCOMPARE(tiles[3], QRect(808, 608, 800, 600));
    }

    void centersIncompleteLastRow()
    {
        const QList<QRect> tiles = ComparisonGeometry::tileRects(3, QRect(0, 0, 1608, 1208), 4.0 / 3.0, 8);
        QCOMPARE(tiles[2], QRect(404, 608, 800, 600));
    }

    void fittedDisplayIsCentered()
    {
        const QRectF tile(0, 0, 1000, 1000);
        const QRectF display = ComparisonGeometry::displayRect(tile, m_imageSize, ZoomState{});
        QCOMPARE(display, QRectF(0, 125, 1000, 750));
    }

    void zoomKeepsPointUnderCursor()
    {
        const QPointF cursor(250, 300);
        const QPointF before = ComparisonGeometry::normalizedPosition(
            ComparisonGeometry::displayRect(m_tile, m_imageSize, ZoomState{}), cursor);

        const ZoomState zoomed = ComparisonGeometry::zoomedAt(ZoomState{}, m_tile, m_imageSize, cursor, 3.0);
        const QPointF after = ComparisonGeometry::normalizedPosition(
            ComparisonGeometry::displayRect(m_tile, m_imageSize, zoomed), cursor);

        QCOMPARE(zoomed.zoom, 3.0);
        QVERIFY(qAbs(after.x() - before.x()) < 1e-9);
        QVERIFY(qAbs(after.y() - before.y()) < 1e-9);
    }

    void zoomIsLimitedToFitAndMaximum()
    {
        QCOMPARE(ComparisonGeometry::zoomedAt(ZoomState{}, m_tile, m_imageSize, QPointF(10, 10), 0.2).zoom, 1.0);
        QCOMPARE(ComparisonGeometry::zoomedAt(ZoomState{}, m_tile, m_imageSize, QPointF(10, 10), 1000.0).zoom,
                 ComparisonGeometry::maximumZoom);
    }

    void panStopsAtImageEdges()
    {
        const ZoomState zoomed{2.0, QPointF(0.5, 0.5)};
        const ZoomState panned = ComparisonGeometry::panned(zoomed, m_tile, m_imageSize, QPointF(5000, 5000));
        const QRectF display = ComparisonGeometry::displayRect(m_tile, m_imageSize, panned);
        QCOMPARE(display.topLeft(), QPointF(0, 0));
    }

    void fittedStateCannotPan()
    {
        const ZoomState panned = ComparisonGeometry::panned(ZoomState{}, m_tile, m_imageSize, QPointF(100, 50));
        QCOMPARE(panned.center, QPointF(0.5, 0.5));
    }

    void actualSizeAccountsForDevicePixelRatio()
    {
        QCOMPARE(ComparisonGeometry::actualSizeZoom(m_tile, m_imageSize, 1.0), 4.0);
        QCOMPARE(ComparisonGeometry::actualSizeZoom(m_tile, m_imageSize, 2.0), 2.0);
    }
};

QTEST_GUILESS_MAIN(ComparisonGeometryTest)
#include "ComparisonGeometryTest.moc"
