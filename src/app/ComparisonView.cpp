#include "ComparisonView.h"

#include "culling/BestPhotoPicker.h"
#include "culling/CullingSession.h"
#include "theme/Theme.h"
#include "widgets/TileOverlayPainter.h"

#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

ComparisonView::ComparisonView(PhotoImageCache& images, const CullingSession& session, QWidget* parent)
    : QWidget(parent)
    , m_images(images)
    , m_session(session)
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

void ComparisonView::setPhotos(const QList<PhotoRecord>* photos)
{
    m_photos = photos;
    m_photoIndexes.clear();
    setGroup(PhotoGroup{});
}

void ComparisonView::setGroup(const PhotoGroup& group)
{
    startTransition();
    m_photoIndexes = m_photos ? group.photoIndexes : QList<qsizetype>();
    m_championPosition = suggestedPosition();
    m_currentPosition = 0;
    if (viewMode() == ViewMode::Duel)
        m_currentPosition = challengerCycle().firstFrom(0).value_or(m_championPosition);
    m_zoom = ZoomState{};
    m_fittedImages.clear();
    requestVisibleImages();
    updateCursor();
    update();
    if (!m_photoIndexes.isEmpty())
        emit currentPhotoChanged(m_photoIndexes[m_currentPosition], m_currentPosition, m_photoIndexes.size());
    emit viewModeChanged(viewMode());
}

ImageLevel ComparisonView::levelForGroupSize(qsizetype photoCount) const
{
    const bool showsDuel = m_mode == ViewMode::Duel && photoCount >= minimumDuelPhotoCount;
    const qsizetype tileCount = showsDuel ? duelTileCount : photoCount;
    const QList<QRect> grid = ComparisonGeometry::tileRects(tileCount, tileArea(), defaultAspectRatio, tileSpacing);
    if (grid.isEmpty())
        return ImageLevel::Thumbnail;
    const QRectF fitted = ComparisonGeometry::fittedRect(grid.first(), QSizeF(defaultAspectRatio, 1.0));
    return neededLevel(fitted, tileCount);
}

const QList<qsizetype>& ComparisonView::photoIndexes() const
{
    return m_photoIndexes;
}

std::optional<qsizetype> ComparisonView::currentPhotoIndex() const
{
    if (m_photoIndexes.isEmpty())
        return std::nullopt;
    return m_photoIndexes[m_currentPosition];
}

std::optional<qsizetype> ComparisonView::championPhotoIndex() const
{
    if (viewMode() != ViewMode::Duel || m_photoIndexes.isEmpty())
        return std::nullopt;
    return m_photoIndexes[m_championPosition];
}

void ComparisonView::selectPhoto(qsizetype photoIndex)
{
    const qsizetype position = m_photoIndexes.indexOf(photoIndex);
    if (position < 0)
        return;
    if (viewMode() != ViewMode::Duel)
        setCurrentPosition(position);
    else if (position != m_championPosition)
        showChallenger(challengerCycle().firstFrom(position));
}

void ComparisonView::selectNextPhoto()
{
    if (viewMode() == ViewMode::Duel)
        showChallenger(challengerCycle().next(m_currentPosition));
    else
        setCurrentPosition(wrappedPosition(m_currentPosition + 1));
}

void ComparisonView::selectPreviousPhoto()
{
    if (viewMode() == ViewMode::Duel)
        showChallenger(challengerCycle().previous(m_currentPosition));
    else
        setCurrentPosition(wrappedPosition(m_currentPosition - 1));
}

ComparisonView::ViewMode ComparisonView::viewMode() const
{
    // Duel mode stays chosen across groups, but a group too small for it is shown as a grid.
    if (m_mode == ViewMode::Duel && !canDuel())
        return ViewMode::Grid;
    return m_mode;
}

bool ComparisonView::canDuel() const
{
    return m_photoIndexes.size() >= minimumDuelPhotoCount;
}

void ComparisonView::setViewMode(ViewMode mode)
{
    if (mode == m_mode)
        return;
    if (mode != ViewMode::Duel) {
        setMode(mode);
        return;
    }
    if (!canDuel())
        return;
    m_championPosition = suggestedPosition();
    setMode(ViewMode::Duel);
    keepChallengerValid();
}

void ComparisonView::lockCurrentPhoto()
{
    if (!canDuel())
        return;
    const qsizetype challenger = viewMode() == ViewMode::Duel ? m_championPosition : m_currentPosition;
    m_championPosition = m_currentPosition;
    setMode(ViewMode::Duel);
    showChallenger(challengerCycle().firstFrom(challenger));
}

void ComparisonView::toggleActualSize()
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

void ComparisonView::setOverlaysVisible(bool visible)
{
    m_showsOverlays = visible;
    update();
}

void ComparisonView::resetZoom()
{
    m_zoom = ZoomState{};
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
    for (const Tile& tile : visibleTiles)
        paintTile(painter, tile, visibleTiles.size());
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
        setCurrentPosition(tile->position);
    m_dragTile = tile;
    m_lastDragPosition = event->position().toPoint();
    updateCursor();
}

void ComparisonView::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_dragTile || m_zoom.isFitted())
        return;
    const QPoint position = event->position().toPoint();
    m_zoom = ComparisonGeometry::panned(m_zoom, m_dragTile->bounds, imageSize(m_dragTile->photoIndex),
                                        position - m_lastDragPosition);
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

QList<ComparisonView::Tile> ComparisonView::tiles() const
{
    if (m_photoIndexes.isEmpty())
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
    QList<Tile> result;
    const QList<QRect> bounds = ComparisonGeometry::tileRects(m_photoIndexes.size(), tileArea(),
                                                              aspectRatio(m_photoIndexes.first()), tileSpacing);
    for (qsizetype position = 0; position < bounds.size(); ++position)
        result.append(Tile{position, m_photoIndexes[position], bounds[position]});
    return result;
}

QList<ComparisonView::Tile> ComparisonView::duelTiles() const
{
    const QList<QRect> bounds = duelBounds();
    if (bounds.size() < duelTileCount)
        return {};
    QList<Tile> result{Tile{m_championPosition, m_photoIndexes[m_championPosition], bounds[0]}};
    if (hasChallenger())
        result.append(Tile{m_currentPosition, m_photoIndexes[m_currentPosition], bounds[1]});
    return result;
}

QList<QRect> ComparisonView::duelBounds() const
{
    return ComparisonGeometry::tileRects(duelTileCount, tileArea(), aspectRatio(m_photoIndexes[m_championPosition]),
                                         tileSpacing);
}

bool ComparisonView::hasChallenger() const
{
    return m_currentPosition != m_championPosition;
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
        return Tile{m_currentPosition, m_photoIndexes[m_currentPosition], rect()};
    case ViewMode::Duel:
        return duelTiles().value(hasChallenger() ? 1 : 0);
    case ViewMode::Grid:
        break;
    }
    return gridTiles().value(m_currentPosition);
}

QSizeF ComparisonView::imageSize(qsizetype photoIndex) const
{
    const QSize oriented = (*m_photos)[photoIndex].orientedPixelSize();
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
        const QRectF display = ComparisonGeometry::displayRect(tile.bounds, imageSize(tile.photoIndex), m_zoom);
        const ImageLevel level = neededLevel(display, visibleTiles.size());
        m_images.request(tile.photoIndex, level, RequestPriority::Visible);
        for (const qsizetype position : prefetchPositions(tile))
            m_images.request(m_photoIndexes[position], level, RequestPriority::Prefetch);
    }
}

QList<qsizetype> ComparisonView::prefetchPositions(const Tile& tile) const
{
    switch (viewMode()) {
    case ViewMode::Single:
        return {wrappedPosition(tile.position + 1), wrappedPosition(tile.position - 1)};
    case ViewMode::Duel: {
        if (tile.position != m_currentPosition || !hasChallenger())
            return {};
        const ChallengerCycle cycle = challengerCycle();
        return {cycle.next(tile.position).value_or(tile.position), cycle.previous(tile.position).value_or(tile.position)};
    }
    case ViewMode::Grid:
        break;
    }
    return {};
}

qsizetype ComparisonView::wrappedPosition(qsizetype position) const
{
    const qsizetype count = m_photoIndexes.size();
    return count == 0 ? 0 : (position % count + count) % count;
}

void ComparisonView::setCurrentPosition(qsizetype position)
{
    if (m_photoIndexes.isEmpty())
        return;
    const qsizetype clamped = std::clamp<qsizetype>(position, 0, m_photoIndexes.size() - 1);
    if (clamped == m_currentPosition)
        return;
    m_currentPosition = clamped;
    if (viewMode() != ViewMode::Grid)
        requestVisibleImages();
    update();
    emit currentPhotoChanged(m_photoIndexes[m_currentPosition], m_currentPosition, m_photoIndexes.size());
}

void ComparisonView::setMode(ViewMode mode)
{
    m_mode = mode;
    m_fittedImages.clear();
    requestVisibleImages();
    update();
    emit viewModeChanged(viewMode());
}

qsizetype ComparisonView::suggestedPosition() const
{
    if (m_photoIndexes.isEmpty())
        return 0;
    const std::optional<qsizetype> best = BestPhotoPicker::bestPhoto(*m_photos, m_photoIndexes);
    return best ? m_photoIndexes.indexOf(*best) : 0;
}

ChallengerCycle ComparisonView::challengerCycle() const
{
    QList<Decision> decisions;
    for (const qsizetype photoIndex : m_photoIndexes)
        decisions.append(m_session.decision(photoIndex));
    return ChallengerCycle(decisions, m_championPosition);
}

void ComparisonView::showChallenger(std::optional<qsizetype> position)
{
    // Without any challenger left, the champion becomes the current photo, so keys decide it.
    setCurrentPosition(position.value_or(m_championPosition));
}

void ComparisonView::keepChallengerValid()
{
    showChallenger(challengerCycle().firstFrom(m_currentPosition));
}

void ComparisonView::zoomAt(const QPoint& point, double zoom)
{
    if (m_photoIndexes.isEmpty())
        return;
    const Tile tile = tileAt(point).value_or(currentTile());
    m_zoom = ComparisonGeometry::zoomedAt(m_zoom, tile.bounds, imageSize(tile.photoIndex), point, zoom);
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
    if (m_photoIndexes.contains(photoIndex))
        update();
}

void ComparisonView::onDecisionsChanged(const QList<qsizetype>& photoIndexes)
{
    m_animatedPhotos.clear();
    for (const qsizetype photoIndex : photoIndexes) {
        if (m_photoIndexes.contains(photoIndex))
            m_animatedPhotos.append(photoIndex);
    }
    if (m_animatedPhotos.isEmpty())
        return;
    if (viewMode() == ViewMode::Duel)
        keepChallengerValid();
    m_decisionAnimation.stop();
    m_decisionAnimation.start();
    update();
}

void ComparisonView::startTransition()
{
    if (!isVisible() || m_photoIndexes.isEmpty())
        return;
    // The previous group fades out over the new one, which also hides its images loading.
    m_previousFrame = grab();
    m_transitionAnimation.stop();
    m_transitionAnimation.start();
}

void ComparisonView::paintTile(QPainter& painter, const Tile& tile, qsizetype tileCount)
{
    const Decision decision = m_session.decision(tile.photoIndex);
    paintImage(painter, tile, tileCount);
    const QRect imageRect = visibleImageRect(tile);
    if (decision == Decision::Reject && viewMode() == ViewMode::Grid) {
        QColor fade = palette().color(QPalette::Window);
        fade.setAlpha(rejectedFadeAlpha);
        painter.fillRect(imageRect, fade);
    }
    if (decision == Decision::Keep)
        paintKeptBorder(painter, imageRect);
    if (tile.position == m_currentPosition && viewMode() != ViewMode::Single)
        paintSelection(painter, imageRect);
    if (m_showsOverlays)
        TileOverlayPainter(painter).paint(imageRect, overlay(tile, decision));
}

QRect ComparisonView::visibleImageRect(const Tile& tile) const
{
    const QRectF display = ComparisonGeometry::displayRect(tile.bounds, imageSize(tile.photoIndex), m_zoom);
    return (display & QRectF(tile.bounds)).toRect();
}

void ComparisonView::paintSelection(QPainter& painter, const QRect& imageRect) const
{
    const double outset = selectionGap + selectionWidth / 2.0;
    paintOutline(painter, QRectF(imageRect).adjusted(-outset, -outset, outset, outset), palette().color(QPalette::Highlight),
                 selectionWidth);
}

void ComparisonView::paintKeptBorder(QPainter& painter, const QRect& imageRect) const
{
    const double inset = keptBorderWidth / 2.0;
    paintOutline(painter, QRectF(imageRect).adjusted(inset, inset, -inset, -inset), Theme::keepColor(), keptBorderWidth);
}

void ComparisonView::paintOutline(QPainter& painter, const QRectF& rect, const QColor& color, double width) const
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, width));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(rect, outlineRadius, outlineRadius);
    painter.restore();
}

TileOverlay ComparisonView::overlay(const Tile& tile, Decision decision) const
{
    const PhotoRecord& photo = (*m_photos)[tile.photoIndex];
    const PhotoRecord& first = (*m_photos)[m_photoIndexes.first()];
    TileOverlay overlay;
    overlay.photoNumber = static_cast<int>(tile.position) + 1;
    overlay.isSuggested = BestPhotoPicker::bestPhoto(*m_photos, m_photoIndexes) == tile.photoIndex;
    overlay.isLocked = viewMode() == ViewMode::Duel && tile.position == m_championPosition;
    overlay.decision = decision;
    overlay.decisionScale = decisionScale(tile.photoIndex);
    overlay.fileName = QFileInfo(photo.file.path).fileName();
    overlay.offsetSeconds = (photo.timestampMilliseconds() - first.timestampMilliseconds()) / 1000.0;
    overlay.relativeSharpness = BestPhotoPicker::relativeSharpness(*m_photos, m_photoIndexes, tile.photoIndex);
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
    const QSizeF size = imageSize(tile.photoIndex);
    const QRectF display = ComparisonGeometry::displayRect(tile.bounds, size, m_zoom);
    return qRound(display.width() * devicePixelRatioF() / size.width() * 100);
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
    if (viewMode() != ViewMode::Duel || m_photoIndexes.isEmpty() || hasChallenger())
        return;
    painter.save();
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(duelBounds().value(1), Qt::AlignCenter | Qt::TextWordWrap,
                     tr("No other photo to compare\nK / X decide the locked photo"));
    painter.restore();
}

void ComparisonView::paintImage(QPainter& painter, const Tile& tile, qsizetype tileCount)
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

QImage ComparisonView::fittedImage(qsizetype photoIndex, const QImage& source, const QSize& size)
{
    const auto cached = m_fittedImages.constFind(photoIndex);
    if (cached != m_fittedImages.cend() && cached->sourceKey == source.cacheKey() && cached->image.size() == size)
        return cached->image;
    const QImage scaled = source.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_fittedImages.insert(photoIndex, FittedImage{source.cacheKey(), scaled});
    return scaled;
}
