#include "GroupView.h"

#include "culling/BestPhotoPicker.h"
#include "culling/CullingSession.h"

#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

GroupView::GroupView(PhotoImageCache& images, const CullingSession& session, QWidget* parent)
    : QWidget(parent)
    , m_images(images)
    , m_session(session)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(200, 150);
    connect(&m_images, &PhotoImageCache::imageReady, this, &GroupView::onImageReady);
    connect(&m_session, &CullingSession::decisionsChanged, this, &GroupView::onDecisionsChanged);
}

void GroupView::setPhotos(const QList<PhotoRecord>* photos)
{
    m_photos = photos;
    setGroup(PhotoGroup{});
}

void GroupView::setGroup(const PhotoGroup& group)
{
    m_photoIndexes = m_photos ? group.photoIndexes : QList<qsizetype>();
    m_currentPosition = 0;
    m_zoom = ZoomState{};
    m_fittedImages.clear();
    requestVisibleImages();
    updateCursor();
    update();
    if (!m_photoIndexes.isEmpty())
        emit currentPhotoChanged(m_photoIndexes.first(), 0, m_photoIndexes.size());
}

ImageLevel GroupView::levelForGroupSize(qsizetype photoCount) const
{
    const QList<QRect> grid = ComparisonGeometry::tileRects(photoCount, rect(), defaultAspectRatio, tileSpacing);
    if (grid.isEmpty())
        return ImageLevel::Thumbnail;
    const QRectF fitted = ComparisonGeometry::fittedRect(grid.first(), QSizeF(defaultAspectRatio, 1.0));
    return neededLevel(fitted, photoCount);
}

const QList<qsizetype>& GroupView::photoIndexes() const
{
    return m_photoIndexes;
}

std::optional<qsizetype> GroupView::currentPhotoIndex() const
{
    if (m_photoIndexes.isEmpty())
        return std::nullopt;
    return m_photoIndexes[m_currentPosition];
}

void GroupView::selectPhoto(qsizetype photoIndex)
{
    const qsizetype position = m_photoIndexes.indexOf(photoIndex);
    if (position >= 0)
        setCurrentPosition(position);
}

void GroupView::selectNextPhoto()
{
    setCurrentPosition(wrappedPosition(m_currentPosition + 1));
}

void GroupView::selectPreviousPhoto()
{
    setCurrentPosition(wrappedPosition(m_currentPosition - 1));
}

void GroupView::toggleSingleMode()
{
    m_singleMode = !m_singleMode;
    m_fittedImages.clear();
    requestVisibleImages();
    update();
}

void GroupView::toggleActualSize()
{
    if (m_photoIndexes.isEmpty())
        return;
    if (!m_zoom.isFitted()) {
        resetZoom();
        return;
    }
    const QPoint cursor = mapFromGlobal(QCursor::pos());
    const std::optional<Tile> hovered = tileAt(cursor);
    const Tile tile = hovered.value_or(currentTile());
    const QPoint anchor = hovered ? cursor : tile.bounds.center();
    zoomAt(anchor, ComparisonGeometry::actualSizeZoom(tile.bounds, imageSize(tile.photoIndex), devicePixelRatioF()));
}

void GroupView::resetZoom()
{
    m_zoom = ZoomState{};
    requestVisibleImages();
    updateCursor();
    update();
}

void GroupView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(28, 28, 28));
    const QList<Tile> visibleTiles = tiles();
    for (const Tile& tile : visibleTiles)
        paintTile(painter, tile, visibleTiles.size());
}

void GroupView::resizeEvent(QResizeEvent*)
{
    m_fittedImages.clear();
    requestVisibleImages();
}

void GroupView::wheelEvent(QWheelEvent* event)
{
    const double steps = event->angleDelta().y() / 120.0;
    zoomAt(event->position().toPoint(), m_zoom.zoom * std::pow(wheelZoomStep, steps));
    event->accept();
}

void GroupView::mousePressEvent(QMouseEvent* event)
{
    const std::optional<Tile> tile = tileAt(event->position().toPoint());
    if (!tile || event->button() != Qt::LeftButton)
        return;
    setCurrentPosition(tile->position);
    m_dragTile = tile;
    m_lastDragPosition = event->position().toPoint();
    updateCursor();
}

void GroupView::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_dragTile || m_zoom.isFitted())
        return;
    const QPoint position = event->position().toPoint();
    m_zoom = ComparisonGeometry::panned(m_zoom, m_dragTile->bounds, imageSize(m_dragTile->photoIndex),
                                        position - m_lastDragPosition);
    m_lastDragPosition = position;
    update();
}

void GroupView::mouseReleaseEvent(QMouseEvent*)
{
    m_dragTile.reset();
    updateCursor();
}

void GroupView::mouseDoubleClickEvent(QMouseEvent*)
{
    toggleActualSize();
}

QList<GroupView::Tile> GroupView::tiles() const
{
    QList<Tile> result;
    if (m_photoIndexes.isEmpty())
        return result;
    if (m_singleMode)
        return {currentTile()};

    const QSizeF firstSize = imageSize(m_photoIndexes.first());
    const double aspectRatio = firstSize.width() / firstSize.height();
    const QList<QRect> bounds = ComparisonGeometry::tileRects(m_photoIndexes.size(), rect(), aspectRatio, tileSpacing);
    for (qsizetype position = 0; position < bounds.size(); ++position)
        result.append(Tile{position, m_photoIndexes[position], bounds[position]});
    return result;
}

std::optional<GroupView::Tile> GroupView::tileAt(const QPoint& point) const
{
    for (const Tile& tile : tiles()) {
        if (tile.bounds.contains(point))
            return tile;
    }
    return std::nullopt;
}

GroupView::Tile GroupView::currentTile() const
{
    if (m_singleMode)
        return Tile{m_currentPosition, m_photoIndexes[m_currentPosition], rect()};
    return tiles().value(m_currentPosition);
}

QSizeF GroupView::imageSize(qsizetype photoIndex) const
{
    const QSize oriented = (*m_photos)[photoIndex].orientedPixelSize();
    if (oriented.isValid() && !oriented.isEmpty())
        return oriented;
    const QImage available = m_images.bestAvailableImage(photoIndex, ImageLevel::Thumbnail);
    return available.isNull() ? QSizeF(defaultAspectRatio, 1.0) : QSizeF(available.size());
}

ImageLevel GroupView::neededLevel(const QRectF& display, qsizetype tileCount) const
{
    const double longSide = std::max(display.width(), display.height()) * devicePixelRatioF();
    const ImageLevel level = PhotoImageCache::levelForLongSide(longSide);
    if (level == ImageLevel::Full && tileCount > maximumFullResolutionTiles)
        return ImageLevel::Screen;
    return level;
}

void GroupView::requestVisibleImages()
{
    const QList<Tile> visibleTiles = tiles();
    for (const Tile& tile : visibleTiles)
        m_images.request(tile.photoIndex, ImageLevel::Thumbnail, RequestPriority::Visible);
    for (const Tile& tile : visibleTiles) {
        const QRectF display = ComparisonGeometry::displayRect(tile.bounds, imageSize(tile.photoIndex), m_zoom);
        const ImageLevel level = neededLevel(display, visibleTiles.size());
        m_images.request(tile.photoIndex, level, RequestPriority::Visible);
        if (!m_singleMode)
            continue;
        for (const qsizetype neighbor : {tile.position + 1, tile.position - 1})
            m_images.request(m_photoIndexes[wrappedPosition(neighbor)], level, RequestPriority::Prefetch);
    }
}

qsizetype GroupView::wrappedPosition(qsizetype position) const
{
    const qsizetype count = m_photoIndexes.size();
    return count == 0 ? 0 : (position % count + count) % count;
}

void GroupView::setCurrentPosition(qsizetype position)
{
    if (m_photoIndexes.isEmpty())
        return;
    const qsizetype clamped = std::clamp<qsizetype>(position, 0, m_photoIndexes.size() - 1);
    if (clamped == m_currentPosition)
        return;
    m_currentPosition = clamped;
    if (m_singleMode)
        requestVisibleImages();
    update();
    emit currentPhotoChanged(m_photoIndexes[m_currentPosition], m_currentPosition, m_photoIndexes.size());
}

void GroupView::zoomAt(const QPoint& point, double zoom)
{
    if (m_photoIndexes.isEmpty())
        return;
    const Tile tile = tileAt(point).value_or(currentTile());
    m_zoom = ComparisonGeometry::zoomedAt(m_zoom, tile.bounds, imageSize(tile.photoIndex), point, zoom);
    requestVisibleImages();
    updateCursor();
    update();
}

void GroupView::updateCursor()
{
    if (m_zoom.isFitted())
        unsetCursor();
    else
        setCursor(m_dragTile ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
}

void GroupView::onImageReady(qsizetype photoIndex)
{
    if (m_photoIndexes.contains(photoIndex))
        update();
}

void GroupView::onDecisionsChanged(const QList<qsizetype>& photoIndexes)
{
    for (const qsizetype photoIndex : photoIndexes) {
        if (m_photoIndexes.contains(photoIndex)) {
            update();
            return;
        }
    }
}

void GroupView::paintTile(QPainter& painter, const Tile& tile, qsizetype tileCount)
{
    const Decision decision = m_session.decision(tile.photoIndex);
    paintImage(painter, tile, tileCount);
    paintDecision(painter, tile, decision);
    paintCaption(painter, tile, decision);
    if (tile.position == m_currentPosition && !m_singleMode)
        paintFrame(painter, tile, palette().highlight().color(), 1.5);
}

void GroupView::paintDecision(QPainter& painter, const Tile& tile, Decision decision) const
{
    if (decision == Decision::Undecided)
        return;
    if (decision == Decision::Reject && !m_singleMode)
        painter.fillRect(tile.bounds, QColor(0, 0, 0, 140));
    paintFrame(painter, tile, decisionColor(decision), 4.5);
}

void GroupView::paintFrame(QPainter& painter, const Tile& tile, const QColor& color, double inset) const
{
    painter.setPen(QPen(color, 3));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(tile.bounds).adjusted(inset, inset, -inset, -inset));
}

QColor GroupView::decisionColor(Decision decision)
{
    switch (decision) {
    case Decision::Keep:
        return QColor(46, 160, 67);
    case Decision::Reject:
        return QColor(210, 50, 50);
    case Decision::Undecided:
        break;
    }
    return QColor(0, 0, 0, 160);
}

void GroupView::paintImage(QPainter& painter, const Tile& tile, qsizetype tileCount)
{
    const QRectF display = ComparisonGeometry::displayRect(tile.bounds, imageSize(tile.photoIndex), m_zoom);
    const QImage source = m_images.bestAvailableImage(tile.photoIndex, neededLevel(display, tileCount));
    if (source.isNull())
        return;

    painter.save();
    painter.setClipRect(tile.bounds);
    if (m_zoom.isFitted()) {
        const QImage fitted = fittedImage(tile.photoIndex, source, (display.size() * devicePixelRatioF()).toSize());
        painter.drawImage(display, fitted);
    } else {
        const QRectF visible = display & QRectF(tile.bounds);
        const double scaleX = source.width() / display.width();
        const double scaleY = source.height() / display.height();
        const QRectF sourceRect((visible.left() - display.left()) * scaleX, (visible.top() - display.top()) * scaleY,
                                visible.width() * scaleX, visible.height() * scaleY);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(visible, source, sourceRect);
    }
    painter.restore();
}

void GroupView::paintCaption(QPainter& painter, const Tile& tile, Decision decision) const
{
    const PhotoRecord& photo = (*m_photos)[tile.photoIndex];
    const PhotoRecord& first = (*m_photos)[m_photoIndexes.first()];
    const double offsetSeconds = (photo.timestampMilliseconds() - first.timestampMilliseconds()) / 1000.0;
    const QString number = tile.position < 9 ? QString("%1  ").arg(tile.position + 1) : QString();
    const QString symbol = decision == Decision::Keep ? "✔ " : decision == Decision::Reject ? "✖ " : "";
    const QString fullText = QString("%1%2%3%4  +%5 s%6")
                                 .arg(symbol, number, suggestionMark(tile.photoIndex), QFileInfo(photo.file.path).fileName())
                                 .arg(offsetSeconds, 0, 'f', 2)
                                 .arg(describeSharpness(tile.photoIndex));

    const QFontMetrics metrics(painter.font());
    const int padding = 8;
    const QString text = metrics.elidedText(fullText, Qt::ElideMiddle, tile.bounds.width() - 4 * padding);
    if (text.isEmpty())
        return;
    const QRect textRect = metrics.boundingRect(text).adjusted(-padding, -padding / 2, padding, padding / 2);
    const QRect captionRect(tile.bounds.left() + padding, tile.bounds.bottom() - textRect.height() - padding,
                            textRect.width(), textRect.height());
    QPainterPath background;
    background.addRoundedRect(captionRect, 4, 4);
    painter.save();
    painter.setClipRect(tile.bounds);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(background, decisionColor(decision));
    painter.setPen(Qt::white);
    painter.drawText(captionRect, Qt::AlignCenter, text);
    painter.restore();
}

QString GroupView::suggestionMark(qsizetype photoIndex) const
{
    return BestPhotoPicker::bestPhoto(*m_photos, m_photoIndexes) == photoIndex ? "★ " : "";
}

QString GroupView::describeSharpness(qsizetype photoIndex) const
{
    const std::optional<double> relative = BestPhotoPicker::relativeSharpness(*m_photos, m_photoIndexes, photoIndex);
    return relative ? QString("  %1%").arg(qRound(*relative * 100)) : QString();
}

QImage GroupView::fittedImage(qsizetype photoIndex, const QImage& source, const QSize& size)
{
    const auto cached = m_fittedImages.constFind(photoIndex);
    if (cached != m_fittedImages.cend() && cached->sourceKey == source.cacheKey() && cached->image.size() == size)
        return cached->image;
    const QImage scaled = source.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_fittedImages.insert(photoIndex, FittedImage{source.cacheKey(), scaled});
    return scaled;
}
