#pragma once

#include <QList>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSizeF>

struct ZoomState
{
    double zoom = 1.0;
    QPointF center{0.5, 0.5};

    bool isFitted() const { return zoom <= 1.0; }
};

class ComparisonGeometry
{
public:
    static constexpr double maximumZoom = 64.0;

    static QList<QRect> tileRects(qsizetype count, const QRect& area, double imageAspectRatio, int spacing);
    static QRectF fittedRect(const QRectF& tile, const QSizeF& imageSize);
    static QRectF displayRect(const QRectF& tile, const QSizeF& imageSize, const ZoomState& state);
    static QPointF normalizedPosition(const QRectF& displayRect, const QPointF& point);
    static ZoomState zoomedAt(const ZoomState& state, const QRectF& tile, const QSizeF& imageSize,
                              const QPointF& point, double zoom);
    static ZoomState panned(const ZoomState& state, const QRectF& tile, const QSizeF& imageSize, const QPointF& delta);
    static ZoomState zoomedOn(const QRectF& tile, const QSizeF& imageSize, const QRectF& normalizedRegion);
    static double actualSizeZoom(const QRectF& tile, const QSizeF& imageSize, double devicePixelRatio);

private:
    static constexpr double fewerColumnsAdvantage = 1.1;

    static QSize gridShape(qsizetype count, const QSize& area, double imageAspectRatio, int spacing);
    static double clampedCenter(double center, double tileLength, double displayLength);
    static ZoomState clamped(const ZoomState& state, const QRectF& tile, const QSizeF& imageSize);
};
