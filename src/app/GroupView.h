#pragma once

#include "culling/ChallengerCycle.h"
#include "culling/ComparisonGeometry.h"
#include "culling/Decision.h"
#include "grouping/PhotoGrouper.h"
#include "loading/PhotoImageCache.h"

#include <QHash>
#include <QPixmap>
#include <QVariantAnimation>
#include <QWidget>

#include <optional>

class CullingSession;
struct TileOverlay;

class GroupView : public QWidget
{
    Q_OBJECT

public:
    enum class ViewMode
    {
        Duel,
        Single,
        Grid,
    };

    GroupView(PhotoImageCache& images, const CullingSession& session, QWidget* parent = nullptr);

    void setPhotos(const QList<PhotoRecord>* photos);
    void setGroup(const PhotoGroup& group);
    ImageLevel levelForGroupSize(qsizetype photoCount) const;

    const QList<qsizetype>& photoIndexes() const;
    std::optional<qsizetype> currentPhotoIndex() const;
    std::optional<qsizetype> championPhotoIndex() const;
    void selectPhoto(qsizetype photoIndex);
    void selectNextPhoto();
    void selectPreviousPhoto();
    ViewMode viewMode() const;
    bool canDuel() const;
    void setViewMode(ViewMode mode);
    void lockCurrentPhoto();
    void toggleActualSize();
    void resetZoom();
    void setOverlaysVisible(bool visible);

signals:
    void currentPhotoChanged(qsizetype photoIndex, qsizetype position, qsizetype count);
    void viewModeChanged(GroupView::ViewMode mode);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    struct Tile
    {
        qsizetype position = 0;
        qsizetype photoIndex = 0;
        QRect bounds;
    };

    struct FittedImage
    {
        qint64 sourceKey = 0;
        QImage image;
    };

    static constexpr int tileSpacing = 12;
    static constexpr int tileMargin = 8;
    static constexpr int maximumFullResolutionTiles = 9;
    static constexpr double wheelZoomStep = 1.25;
    static constexpr double defaultAspectRatio = 4.0 / 3.0;
    static constexpr int numberedPhotoCount = 9;
    static constexpr qsizetype duelTileCount = 2;
    static constexpr qsizetype minimumDuelPhotoCount = 3;
    static constexpr int rejectedFadeAlpha = 160;
    static constexpr int selectionWidth = 3;
    static constexpr int selectionGap = 2;
    static constexpr int keptBorderWidth = 5;
    static constexpr double outlineRadius = 4.0;
    static constexpr int decisionAnimationMilliseconds = 100;
    static constexpr int transitionMilliseconds = 80;
    static constexpr double decisionPopScale = 0.4;

    PhotoImageCache& m_images;
    const CullingSession& m_session;
    const QList<PhotoRecord>* m_photos = nullptr;
    QList<qsizetype> m_photoIndexes;
    qsizetype m_currentPosition = 0;
    qsizetype m_championPosition = 0;
    ViewMode m_mode = ViewMode::Grid;
    ZoomState m_zoom;
    std::optional<Tile> m_dragTile;
    QPoint m_lastDragPosition;
    QHash<qsizetype, FittedImage> m_fittedImages;
    bool m_showsOverlays = true;
    QVariantAnimation m_decisionAnimation;
    QList<qsizetype> m_animatedPhotos;
    QVariantAnimation m_transitionAnimation;
    QPixmap m_previousFrame;

    QList<Tile> tiles() const;
    QList<Tile> gridTiles() const;
    QList<Tile> duelTiles() const;
    QList<QRect> duelBounds() const;
    bool hasChallenger() const;
    QRect tileArea() const;
    std::optional<Tile> tileAt(const QPoint& point) const;
    Tile currentTile() const;
    QSizeF imageSize(qsizetype photoIndex) const;
    double aspectRatio(qsizetype photoIndex) const;
    ImageLevel neededLevel(const QRectF& display, qsizetype tileCount) const;
    void requestVisibleImages();
    QList<qsizetype> prefetchPositions(const Tile& tile) const;
    qsizetype wrappedPosition(qsizetype position) const;
    void setCurrentPosition(qsizetype position);
    void setMode(ViewMode mode);
    qsizetype suggestedPosition() const;
    ChallengerCycle challengerCycle() const;
    void showChallenger(std::optional<qsizetype> position);
    void keepChallengerValid();
    void zoomAt(const QPoint& point, double zoom);
    void updateCursor();
    void onImageReady(qsizetype photoIndex);
    void onDecisionsChanged(const QList<qsizetype>& photoIndexes);
    void startTransition();

    void paintTile(QPainter& painter, const Tile& tile, qsizetype tileCount);
    void paintImage(QPainter& painter, const Tile& tile, qsizetype tileCount);
    QRect visibleImageRect(const Tile& tile) const;
    void paintSelection(QPainter& painter, const QRect& imageRect) const;
    void paintKeptBorder(QPainter& painter, const QRect& imageRect) const;
    void paintOutline(QPainter& painter, const QRectF& rect, const QColor& color, double width) const;
    TileOverlay overlay(const Tile& tile, Decision decision) const;
    double decisionScale(qsizetype photoIndex) const;
    std::optional<int> zoomPercent(const Tile& tile) const;
    void paintTransition(QPainter& painter) const;
    void paintNoChallenger(QPainter& painter) const;
    QImage fittedImage(qsizetype photoIndex, const QImage& source, const QSize& size);
};
