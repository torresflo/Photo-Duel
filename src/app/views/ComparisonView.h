#pragma once

#include "comparison/ComparisonGeometry.h"
#include "comparison/ComparisonSelection.h"
#include "culling/Decision.h"
#include "grouping/PhotoGrouper.h"
#include "loading/PhotoImageCache.h"

#include <QHash>
#include <QPixmap>
#include <QVariantAnimation>
#include <QWidget>

#include <functional>
#include <optional>

class CullingSession;
struct TileOverlay;

class ComparisonView : public QWidget
{
    Q_OBJECT

public:
    static constexpr Qt::Key blinkKey = Qt::Key_B;

    ComparisonView(const QList<PhotoRecord>& photos, PhotoImageCache& images, const CullingSession& session,
                   QWidget* parent = nullptr);

    void clear();
    void setGroup(const PhotoGroup& group);
    void prefetchGroup(const PhotoGroup& group);

    const QList<qsizetype>& photoIndexes() const;
    std::optional<qsizetype> currentPhotoIndex() const;
    std::optional<qsizetype> championPhotoIndex() const;
    std::optional<qsizetype> suggestedPhotoIndex() const;
    void selectPhoto(qsizetype photoIndex);
    void selectNextPhoto();
    void selectPreviousPhoto();
    ViewMode viewMode() const;
    bool canDuel() const;
    void setViewMode(ViewMode mode);
    void lockCurrentPhoto();
    void toggleActualSize();
    bool zoomToNextFace();
    void resetZoom();
    bool isZoomed() const;
    void setOverlaysVisible(bool visible);
    void setFaceParameters(const FaceParameters& parameters);

signals:
    void currentPhotoChanged(qsizetype photoIndex, qsizetype position, qsizetype count);
    void viewModeChanged(ViewMode mode);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    struct Tile
    {
        qsizetype position = 0;
        qsizetype photoIndex = 0;
        QRect bounds;
        QSizeF imageSize;
        QRectF displayRect;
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
    static constexpr qsizetype duelTileCount = 2;
    static constexpr int decisionAnimationMilliseconds = 100;
    static constexpr int transitionMilliseconds = 80;
    static constexpr double decisionPopScale = 0.4;
    static constexpr double faceZoomMargin = 1.6;

    const QList<PhotoRecord>& m_photos;
    PhotoImageCache& m_images;
    const CullingSession& m_session;
    ComparisonSelection m_selection;
    ZoomState m_zoom;
    std::optional<qsizetype> m_zoomedFace;
    std::optional<Tile> m_dragTile;
    QPoint m_lastDragPosition;
    QHash<qsizetype, FittedImage> m_fittedImages;
    bool m_showsOverlays = true;
    QVariantAnimation m_decisionAnimation;
    QList<qsizetype> m_animatedPhotos;
    QVariantAnimation m_transitionAnimation;
    QPixmap m_previousFrame;

    ImageLevel levelForGroupSize(qsizetype photoCount) const;
    QList<Tile> tiles() const;
    QList<Tile> gridTiles() const;
    QList<Tile> duelTiles() const;
    QList<QRect> duelBounds() const;
    QRect tileArea() const;
    std::optional<Tile> tileAt(const QPoint& point) const;
    Tile currentTile() const;
    Tile createTile(qsizetype position, const QRect& bounds) const;
    QSizeF imageSize(qsizetype photoIndex) const;
    double aspectRatio(qsizetype photoIndex) const;
    ImageLevel neededLevel(const QRectF& display, qsizetype tileCount) const;
    void requestVisibleImages();
    QList<qsizetype> prefetchPositions(const Tile& tile) const;
    void showGroup();
    void changeSelection(const std::function<void()>& change);
    void emitCurrentPhotoChanged();
    void zoomAt(const QPoint& point, double zoom);
    void updateCursor();
    void onImageReady(qsizetype photoIndex);
    void onDecisionsChanged(const QList<qsizetype>& photoIndexes);
    void startTransition();
    void setBlinking(bool blinking);

    void paintTile(QPainter& painter, const Tile& tile, qsizetype tileCount, std::optional<qsizetype> suggestedPhoto);
    void paintImage(QPainter& painter, const Tile& tile, qsizetype tileCount);
    QRect visibleImageRect(const Tile& tile) const;
    TileOverlay overlay(const Tile& tile, std::optional<qsizetype> suggestedPhoto) const;
    double decisionScale(qsizetype photoIndex) const;
    std::optional<int> zoomPercent(const Tile& tile) const;
    void paintTransition(QPainter& painter) const;
    void paintNoChallenger(QPainter& painter) const;
    QImage fittedImage(qsizetype photoIndex, const QImage& source, const QSize& size);
};
