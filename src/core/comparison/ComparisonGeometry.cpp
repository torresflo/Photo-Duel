#include "comparison/ComparisonGeometry.h"

#include <algorithm>
#include <cmath>

QList<QRect> ComparisonGeometry::tileRects(qsizetype count, const QRect& area, double imageAspectRatio, int spacing)
{
    QList<QRect> tiles;
    if (count <= 0 || area.isEmpty())
        return tiles;
    const QSize shape = gridShape(count, area.size(), imageAspectRatio, spacing);
    const int columns = shape.width();
    const int rows = shape.height();
    const int tileWidth = (area.width() - spacing * (columns - 1)) / columns;
    const int tileHeight = (area.height() - spacing * (rows - 1)) / rows;

    for (qsizetype index = 0; index < count; ++index) {
        const int row = static_cast<int>(index / columns);
        const int column = static_cast<int>(index % columns);
        const qsizetype tilesInRow = std::min<qsizetype>(columns, count - static_cast<qsizetype>(row) * columns);
        const int rowOffset = static_cast<int>(columns - tilesInRow) * (tileWidth + spacing) / 2;
        tiles.append(QRect(area.left() + rowOffset + column * (tileWidth + spacing),
                           area.top() + row * (tileHeight + spacing), tileWidth, tileHeight));
    }
    return tiles;
}

QRectF ComparisonGeometry::fittedRect(const QRectF& tile, const QSizeF& imageSize)
{
    if (imageSize.isEmpty())
        return tile;
    QRectF fitted(QPointF(), imageSize.scaled(tile.size(), Qt::KeepAspectRatio));
    fitted.moveCenter(tile.center());
    return fitted;
}

QRectF ComparisonGeometry::displayRect(const QRectF& tile, const QSizeF& imageSize, const ZoomState& state)
{
    const QSizeF size = fittedRect(tile, imageSize).size() * std::max(1.0, state.zoom);
    const double centerX = clampedCenter(state.center.x(), tile.width(), size.width());
    const double centerY = clampedCenter(state.center.y(), tile.height(), size.height());
    return QRectF(tile.center().x() - centerX * size.width(), tile.center().y() - centerY * size.height(),
                  size.width(), size.height());
}

QPointF ComparisonGeometry::normalizedPosition(const QRectF& displayRect, const QPointF& point)
{
    if (displayRect.isEmpty())
        return {0.5, 0.5};
    return {std::clamp((point.x() - displayRect.left()) / displayRect.width(), 0.0, 1.0),
            std::clamp((point.y() - displayRect.top()) / displayRect.height(), 0.0, 1.0)};
}

ZoomState ComparisonGeometry::zoomedAt(const ZoomState& state, const QRectF& tile, const QSizeF& imageSize,
                                       const QPointF& point, double zoom)
{
    const QPointF anchor = normalizedPosition(displayRect(tile, imageSize, state), point);
    ZoomState result;
    result.zoom = std::clamp(zoom, 1.0, maximumZoom);
    const QSizeF size = fittedRect(tile, imageSize).size() * result.zoom;
    const QPointF offset = point - tile.center();
    result.center = QPointF(anchor.x() - offset.x() / size.width(), anchor.y() - offset.y() / size.height());
    return clamped(result, tile, imageSize);
}

ZoomState ComparisonGeometry::panned(const ZoomState& state, const QRectF& tile, const QSizeF& imageSize,
                                     const QPointF& delta)
{
    const QRectF display = displayRect(tile, imageSize, state);
    ZoomState result = clamped(state, tile, imageSize);
    result.center -= QPointF(delta.x() / display.width(), delta.y() / display.height());
    return clamped(result, tile, imageSize);
}

ZoomState ComparisonGeometry::zoomedOn(const QRectF& tile, const QSizeF& imageSize, const QRectF& normalizedRegion)
{
    const QSizeF fitted = fittedRect(tile, imageSize).size();
    const QSizeF region(normalizedRegion.width() * fitted.width(), normalizedRegion.height() * fitted.height());
    if (region.isEmpty())
        return {};
    ZoomState result;
    result.zoom = std::clamp(std::min(tile.width() / region.width(), tile.height() / region.height()), 1.0, maximumZoom);
    result.center = normalizedRegion.center();
    return clamped(result, tile, imageSize);
}

double ComparisonGeometry::actualSizeZoom(const QRectF& tile, const QSizeF& imageSize, double devicePixelRatio)
{
    const QRectF fitted = fittedRect(tile, imageSize);
    if (fitted.isEmpty() || imageSize.isEmpty())
        return 1.0;
    return std::max(1.0, imageSize.width() / devicePixelRatio / fitted.width());
}

QSize ComparisonGeometry::gridShape(qsizetype count, const QSize& area, double imageAspectRatio, int spacing)
{
    // Side by side is easier to compare, so fewer columns must win by a clear margin.
    QSize best(static_cast<int>(count), 1);
    double bestImageArea = -1.0;
    for (int columns = static_cast<int>(count); columns >= 1; --columns) {
        const int rows = static_cast<int>((count + columns - 1) / columns);
        const double tileWidth = (area.width() - spacing * (columns - 1.0)) / columns;
        const double tileHeight = (area.height() - spacing * (rows - 1.0)) / rows;
        if (tileWidth <= 0 || tileHeight <= 0)
            continue;
        const double imageWidth = std::min(tileWidth, tileHeight * imageAspectRatio);
        const double imageArea = imageWidth * imageWidth / imageAspectRatio;
        if (imageArea > bestImageArea * fewerColumnsAdvantage) {
            bestImageArea = imageArea;
            best = QSize(columns, rows);
        }
    }
    return best;
}

double ComparisonGeometry::clampedCenter(double center, double tileLength, double displayLength)
{
    if (displayLength <= tileLength)
        return 0.5;
    const double margin = tileLength / (2.0 * displayLength);
    return std::clamp(center, margin, 1.0 - margin);
}

ZoomState ComparisonGeometry::clamped(const ZoomState& state, const QRectF& tile, const QSizeF& imageSize)
{
    const QSizeF size = fittedRect(tile, imageSize).size() * std::max(1.0, state.zoom);
    ZoomState result = state;
    result.center = QPointF(clampedCenter(state.center.x(), tile.width(), size.width()),
                            clampedCenter(state.center.y(), tile.height(), size.height()));
    return result;
}
