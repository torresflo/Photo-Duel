#include "views/ComparisonView.h"

#include "comparison/BestPhotoPicker.h"
#include "comparison/BlinkFinder.h"
#include "culling/CullingSession.h"
#include "widgets/TileOverlayPainter.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <cmath>

ComparisonView::ComparisonView(const QList<PhotoRecord>& photos, PhotoImageCache& images, const CullingSession& session,
                               QWidget* parent)
    : QWidget(parent)
    , m_photos(photos)
    , m_images(images)
    , m_session(session)
    , m_selection(photos, session)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(200, 150);
    connect(&m_images, &PhotoImageCache::imageReady, this, &ComparisonView::onImageReady);
    connect(&m_session, &CullingSession::decisionsChanged, this, &ComparisonView::onDecisionsChanged);

    m_decisionAnimation.setDuration(decisionAnimationMilliseconds);
    m_decisionAnimation.setStartValue(0.0);
    m_decisionAnimation.setEndValue(1.0);
    m_decisionAnimation.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_decisionAnimation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));

    m_transitionAnimation.setDuration(transitionMilliseconds);
    m_transitionAnimation.setStartValue(1.0);
    m_transitionAnimation.setEndValue(0.0);
    connect(&m_transitionAnimation, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&m_transitionAnimation, &QVariantAnimation::finished, this, [this] { m_previousFrame = QPixmap(); });
}

void ComparisonView::clear()
{
    // No transition: the previous group no longer matches the new photos.
    m_selection.setGroup({});
    showGroup();
}

void ComparisonView::setGroup(const PhotoGroup& group)
{
    startTransition();
    m_selection.setGroup(group.photoIndexes);
    showGroup();
}

void ComparisonView::prefetchGroup(const PhotoGroup& group)
{
    const ImageLevel level = levelForGroupSize(group.photoIndexes.size());
    for (const qsizetype photoIndex : group.photoIndexes)
        m_images.request(photoIndex, ImageLevel::Thumbnail, RequestPriority::Prefetch);
    for (const qsizetype photoIndex : group.photoIndexes)
        m_images.request(photoIndex, level, RequestPriority::Prefetch);
}

ImageLevel ComparisonView::levelForGroupSize(qsizetype photoCount) const
{
    const qsizetype tileCount = m_selection.viewModeFor(photoCount) == ViewMode::Duel ? duelTileCount : photoCount;
    const QList<QRect> grid = ComparisonGeometry::tileRects(tileCount, tileArea(), defaultAspectRatio, tileSpacing);
    if (grid.isEmpty())
        return ImageLevel::Thumbnail;
    const QRectF fitted = ComparisonGeometry::fittedRect(grid.first(), QSizeF(defaultAspectRatio, 1.0));
    return neededLevel(fitted, tileCount);
}

const QList<qsizetype>& ComparisonView::photoIndexes() const
{
    return m_selection.photoIndexes();
}

std::optional<qsizetype> ComparisonView::currentPhotoIndex() const
{
    return m_selection.currentPhotoIndex();
}

std::optional<qsizetype> ComparisonView::championPhotoIndex() const
{
    return m_selection.championPhotoIndex();
}

std::optional<qsizetype> ComparisonView::suggestedPhotoIndex() const
{
    return m_selection.suggestedPhotoIndex();
}

void ComparisonView::selectPhoto(qsizetype photoIndex)
{
    changeSelection([this, photoIndex] { m_selection.selectPhoto(photoIndex); });
}

void ComparisonView::selectNextPhoto()
{
    changeSelection([this] { m_selection.selectNext(); });
}

void ComparisonView::selectPreviousPhoto()
{
    changeSelection([this] { m_selection.selectPrevious(); });
}

ViewMode ComparisonView::viewMode() const
{
    return m_selection.viewMode();
}

bool ComparisonView::canDuel() const
{
    return m_selection.canDuel();
}

void ComparisonView::setViewMode(ViewMode mode)
{
    changeSelection([this, mode] { m_selection.setViewMode(mode); });
}

void ComparisonView::lockCurrentPhoto()
{
    changeSelection([this] { m_selection.lockCurrentPhoto(); });
}

void ComparisonView::toggleActualSize()
{
    if (m_selection.photoIndexes().isEmpty())
        return;
    if (!m_zoom.isFitted()) {
        resetZoom();
        return;
    }
    const QPoint cursor = mapFromGlobal(QCursor::pos());
    const std::optional<Tile> hovered = tileAt(cursor);
    const Tile tile = hovered.value_or(currentTile());
    const QPoint anchor = hovered ? cursor : tile.bounds.center();
    zoomAt(anchor, ComparisonGeometry::actualSizeZoom(tile.bounds, tile.imageSize, devicePixelRatioF()));
}

bool ComparisonView::zoomToNextFace()
{
    if (m_selection.photoIndexes().isEmpty())
        return false;
    const Tile tile = currentTile();
    const std::optional<FaceAnalysis>& analysis = m_photos[tile.photoIndex].faces;
    if (!analysis || analysis->faces.isEmpty())
        return false;
    const qsizetype next = m_zoomedFace ? *m_zoomedFace + 1 : 0;
    if (next >= analysis->faces.size()) {
        resetZoom();
        return true;
    }
    QRectF region = analysis->faces[next].box;
    const QPointF center = region.center();
    region.setSize(region.size() * faceZoomMargin);
    region.moveCenter(center);
    m_zoom = ComparisonGeometry::zoomedOn(tile.bounds, tile.imageSize, region);
    m_zoomedFace = next;
    requestVisibleImages();
    updateCursor();
    update();
    return true;
}

void ComparisonView::setOverlaysVisible(bool visible)
{
    m_showsOverlays = visible;
    update();
}

void ComparisonView::setFaceParameters(const FaceParameters& parameters)
{
    m_selection.setFaceParameters(parameters);
    update();
}

void ComparisonView::resetZoom()
{
    m_zoom = ZoomState{};
    m_zoomedFace.reset();
    requestVisibleImages();
    updateCursor();
    update();
}

bool ComparisonView::isZoomed() const
{
    return !m_zoom.isFitted();
}

void ComparisonView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Window));
    const QList<Tile> visibleTiles = tiles();
    const std::optional<qsizetype> suggestedPhoto = m_selection.suggestedPhotoIndex();
    for (const Tile& tile : visibleTiles)
        paintTile(painter, tile, visibleTiles.size(), suggestedPhoto);
    paintNoChallenger(painter);
    paintTransition(painter);
}

void ComparisonView::resizeEvent(QResizeEvent*)
{
    m_fittedImages.clear();
    requestVisibleImages();
}

void ComparisonView::wheelEvent(QWheelEvent* event)
{
    const double steps = event->angleDelta().y() / 120.0;
    zoomAt(event->position().toPoint(), m_zoom.zoom * std::pow(wheelZoomStep, steps));
    event->accept();
}

void ComparisonView::mousePressEvent(QMouseEvent* event)
{
    const std::optional<Tile> tile = tileAt(event->position().toPoint());
    if (!tile || event->button() != Qt::LeftButton)
        return;
    if (viewMode() != ViewMode::Duel)
        selectPhoto(tile->photoIndex);
    m_dragTile = tile;
    m_lastDragPosition = event->position().toPoint();
    updateCursor();
}

void ComparisonView::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_dragTile || m_zoom.isFitted())
        return;
    const QPoint position = event->position().toPoint();
    m_zoom = ComparisonGeometry::panned(m_zoom, m_dragTile->bounds, m_dragTile->imageSize, position - m_lastDragPosition);
    m_lastDragPosition = position;
    update();
}

void ComparisonView::mouseReleaseEvent(QMouseEvent*)
{
    m_dragTile.reset();
    updateCursor();
}

void ComparisonView::mouseDoubleClickEvent(QMouseEvent*)
{
    toggleActualSize();
}

void ComparisonView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() != blinkKey)
        QWidget::keyPressEvent(event);
    else if (!event->isAutoRepeat())
        setBlinking(true);
}

void ComparisonView::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() != blinkKey)
        QWidget::keyReleaseEvent(event);
    else if (!event->isAutoRepeat())
        setBlinking(false);
}

void ComparisonView::focusOutEvent(QFocusEvent* event)
{
    // The release of a key held while the focus leaves never arrives.
    setBlinking(false);
    QWidget::focusOutEvent(event);
}

QList<ComparisonView::Tile> ComparisonView::tiles() const
{
    if (m_selection.photoIndexes().isEmpty())
        return {};
    switch (viewMode()) {
    case ViewMode::Single:
        return {currentTile()};
    case ViewMode::Duel:
        return duelTiles();
    case ViewMode::Grid:
        break;
    }
    return gridTiles();
}

QList<ComparisonView::Tile> ComparisonView::gridTiles() const
{
    const QList<qsizetype>& photoIndexes = m_selection.photoIndexes();
    QList<Tile> result;
    const QList<QRect> bounds = ComparisonGeometry::tileRects(photoIndexes.size(), tileArea(),
                                                              aspectRatio(photoIndexes.first()), tileSpacing);
    for (qsizetype position = 0; position < bounds.size(); ++position)
        result.append(createTile(m_selection.displayedPosition(position), bounds[position]));
    return result;
}

QList<ComparisonView::Tile> ComparisonView::duelTiles() const
{
    const QList<QRect> bounds = duelBounds();
    if (bounds.size() < duelTileCount)
        return {};
    QList<Tile> result{createTile(m_selection.displayedPosition(m_selection.championPosition()), bounds[0])};
    if (m_selection.hasChallenger())
        result.append(createTile(m_selection.displayedPosition(m_selection.currentPosition()), bounds[1]));
    return result;
}

QList<QRect> ComparisonView::duelBounds() const
{
    const qsizetype championIndex = m_selection.photoIndexes()[m_selection.championPosition()];
    return ComparisonGeometry::tileRects(duelTileCount, tileArea(), aspectRatio(championIndex), tileSpacing);
}

QRect ComparisonView::tileArea() const
{
    // Leaves room around the edge tiles for the selection outline drawn outside the photo.
    return rect().adjusted(tileMargin, tileMargin, -tileMargin, -tileMargin);
}

std::optional<ComparisonView::Tile> ComparisonView::tileAt(const QPoint& point) const
{
    for (const Tile& tile : tiles()) {
        if (tile.bounds.contains(point))
            return tile;
    }
    return std::nullopt;
}

ComparisonView::Tile ComparisonView::currentTile() const
{
    switch (viewMode()) {
    case ViewMode::Single:
        return createTile(m_selection.displayedPosition(m_selection.currentPosition()), rect());
    case ViewMode::Duel:
        return duelTiles().value(m_selection.hasChallenger() ? 1 : 0);
    case ViewMode::Grid:
        break;
    }
    return gridTiles().value(m_selection.currentPosition());
}

ComparisonView::Tile ComparisonView::createTile(qsizetype position, const QRect& bounds) const
{
    const qsizetype photoIndex = m_selection.photoIndexes()[position];
    const QSizeF size = imageSize(photoIndex);
    return Tile{position, photoIndex, bounds, size, ComparisonGeometry::displayRect(bounds, size, m_zoom)};
}

QSizeF ComparisonView::imageSize(qsizetype photoIndex) const
{
    const QSize oriented = m_photos[photoIndex].orientedPixelSize();
    if (oriented.isValid() && !oriented.isEmpty())
        return oriented;
    const QImage available = m_images.bestAvailableImage(photoIndex, ImageLevel::Thumbnail);
    return available.isNull() ? QSizeF(defaultAspectRatio, 1.0) : QSizeF(available.size());
}

double ComparisonView::aspectRatio(qsizetype photoIndex) const
{
    const QSizeF size = imageSize(photoIndex);
    return size.width() / size.height();
}

ImageLevel ComparisonView::neededLevel(const QRectF& display, qsizetype tileCount) const
{
    const double longSide = std::max(display.width(), display.height()) * devicePixelRatioF();
    const ImageLevel level = PhotoImageCache::levelForLongSide(longSide);
    if (level == ImageLevel::Full && tileCount > maximumFullResolutionTiles)
        return ImageLevel::Screen;
    return level;
}

void ComparisonView::requestVisibleImages()
{
    const QList<Tile> visibleTiles = tiles();
    for (const Tile& tile : visibleTiles)
        m_images.request(tile.photoIndex, ImageLevel::Thumbnail, RequestPriority::Visible);
    for (const Tile& tile : visibleTiles) {
        const ImageLevel level = neededLevel(tile.displayRect, visibleTiles.size());
        m_images.request(tile.photoIndex, level, RequestPriority::Visible);
        for (const qsizetype position : prefetchPositions(tile))
            m_images.request(m_selection.photoIndexes()[position], level, RequestPriority::Prefetch);
    }
}

QList<qsizetype> ComparisonView::prefetchPositions(const Tile& tile) const
{
    if (viewMode() == ViewMode::Grid || tile.position != m_selection.currentPosition())
        return {};
    return {m_selection.nextPosition(), m_selection.previousPosition()};
}

void ComparisonView::showGroup()
{
    m_zoom = ZoomState{};
    m_zoomedFace.reset();
    m_fittedImages.clear();
    requestVisibleImages();
    updateCursor();
    update();
    if (!m_selection.photoIndexes().isEmpty())
        emitCurrentPhotoChanged();
    emit viewModeChanged(viewMode());
}

void ComparisonView::changeSelection(const std::function<void()>& change)
{
    const ViewMode previousMode = viewMode();
    const qsizetype previousPosition = m_selection.currentPosition();
    const qsizetype previousChampion = m_selection.championPosition();
    change();
    const bool modeChanged = viewMode() != previousMode;
    const bool positionChanged = m_selection.currentPosition() != previousPosition;
    if (!modeChanged && !positionChanged && m_selection.championPosition() == previousChampion)
        return;
    if (modeChanged)
        m_fittedImages.clear();
    if (modeChanged || viewMode() != ViewMode::Grid)
        requestVisibleImages();
    update();
    if (modeChanged)
        emit viewModeChanged(viewMode());
    if (positionChanged)
        emitCurrentPhotoChanged();
}

void ComparisonView::emitCurrentPhotoChanged()
{
    emit currentPhotoChanged(*m_selection.currentPhotoIndex(), m_selection.currentPosition(),
                             m_selection.photoIndexes().size());
}

void ComparisonView::zoomAt(const QPoint& point, double zoom)
{
    if (m_selection.photoIndexes().isEmpty())
        return;
    const Tile tile = tileAt(point).value_or(currentTile());
    m_zoom = ComparisonGeometry::zoomedAt(m_zoom, tile.bounds, tile.imageSize, point, zoom);
    m_zoomedFace.reset();
    requestVisibleImages();
    updateCursor();
    update();
}

void ComparisonView::updateCursor()
{
    if (m_zoom.isFitted())
        unsetCursor();
    else
        setCursor(m_dragTile ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
}

void ComparisonView::onImageReady(qsizetype photoIndex)
{
    if (m_selection.photoIndexes().contains(photoIndex))
        update();
}

void ComparisonView::onDecisionsChanged(const QList<qsizetype>& photoIndexes)
{
    m_animatedPhotos.clear();
    for (const qsizetype photoIndex : photoIndexes) {
        if (m_selection.photoIndexes().contains(photoIndex))
            m_animatedPhotos.append(photoIndex);
    }
    if (m_animatedPhotos.isEmpty())
        return;
    changeSelection([this] { m_selection.keepChallengerValid(); });
    m_decisionAnimation.stop();
    m_decisionAnimation.start();
    update();
}

void ComparisonView::startTransition()
{
    if (!isVisible() || m_selection.photoIndexes().isEmpty())
        return;
    // The previous group fades out over the new one, which also hides its images loading.
    m_previousFrame = grab();
    m_transitionAnimation.stop();
    m_transitionAnimation.start();
}

void ComparisonView::setBlinking(bool blinking)
{
    m_selection.setBlinking(blinking);
    requestVisibleImages();
    update();
}

void ComparisonView::paintTile(QPainter& painter, const Tile& tile, qsizetype tileCount,
                               std::optional<qsizetype> suggestedPhoto)
{
    paintImage(painter, tile, tileCount);
    TileOverlayPainter(painter, palette()).paint(visibleImageRect(tile), overlay(tile, suggestedPhoto));
}

QRect ComparisonView::visibleImageRect(const Tile& tile) const
{
    return (tile.displayRect & QRectF(tile.bounds)).toRect();
}

TileOverlay ComparisonView::overlay(const Tile& tile, std::optional<qsizetype> suggestedPhoto) const
{
    const PhotoRecord& photo = m_photos[tile.photoIndex];
    const PhotoRecord& first = m_photos[m_selection.photoIndexes().first()];
    const Decision decision = m_session.decision(tile.photoIndex);
    TileOverlay overlay;
    overlay.isSelected = tile.position == m_selection.currentPosition() && viewMode() != ViewMode::Single;
    overlay.isFaded = decision == Decision::Reject && viewMode() == ViewMode::Grid;
    overlay.showsLabels = m_showsOverlays;
    overlay.photoNumber = static_cast<int>(tile.position) + 1;
    overlay.isSuggested = suggestedPhoto == tile.photoIndex;
    overlay.isLocked = viewMode() == ViewMode::Duel && tile.position == m_selection.championPosition();
    overlay.decision = decision;
    overlay.decisionScale = decisionScale(tile.photoIndex);
    overlay.fileName = photo.fileName();
    overlay.offsetSeconds = (photo.timestampMilliseconds() - first.timestampMilliseconds()) / 1000.0;
    if (suggestedPhoto) {
        overlay.comparesFaces = BestPhotoPicker::comparesFaces(m_photos, m_selection.photoIndexes(), m_selection.faceParameters());
        overlay.relativeSharpness = BestPhotoPicker::relativeSharpness(photo, m_photos[*suggestedPhoto], overlay.comparesFaces);
    }
    overlay.hasClosedEyes = BlinkFinder::photosWithClosedEyes(m_photos, m_selection.photoIndexes(), m_selection.faceParameters())
                                .contains(tile.photoIndex);
    overlay.zoomPercent = zoomPercent(tile);
    return overlay;
}

double ComparisonView::decisionScale(qsizetype photoIndex) const
{
    if (m_decisionAnimation.state() != QAbstractAnimation::Running || !m_animatedPhotos.contains(photoIndex))
        return 1.0;
    return 1.0 + decisionPopScale * (1.0 - m_decisionAnimation.currentValue().toDouble());
}

std::optional<int> ComparisonView::zoomPercent(const Tile& tile) const
{
    if (m_zoom.isFitted())
        return std::nullopt;
    return qRound(tile.displayRect.width() * devicePixelRatioF() / tile.imageSize.width() * 100);
}

void ComparisonView::paintTransition(QPainter& painter) const
{
    if (m_previousFrame.isNull() || m_transitionAnimation.state() != QAbstractAnimation::Running)
        return;
    painter.save();
    painter.setOpacity(m_transitionAnimation.currentValue().toDouble());
    painter.drawPixmap(0, 0, m_previousFrame);
    painter.restore();
}

void ComparisonView::paintNoChallenger(QPainter& painter) const
{
    if (viewMode() != ViewMode::Duel || m_selection.hasChallenger())
        return;
    painter.save();
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(duelBounds().value(1), Qt::AlignCenter | Qt::TextWordWrap,
                     tr("No other photo to compare\nK / X decide the locked photo"));
    painter.restore();
}

void ComparisonView::paintImage(QPainter& painter, const Tile& tile, qsizetype tileCount)
{
    const QRectF& display = tile.displayRect;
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

QImage ComparisonView::fittedImage(qsizetype photoIndex, const QImage& source, const QSize& size)
{
    const auto cached = m_fittedImages.constFind(photoIndex);
    if (cached != m_fittedImages.cend() && cached->sourceKey == source.cacheKey() && cached->image.size() == size)
        return cached->image;
    const QImage scaled = source.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_fittedImages.insert(photoIndex, FittedImage{source.cacheKey(), scaled});
    return scaled;
}
