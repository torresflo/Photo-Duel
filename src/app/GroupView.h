#pragma once

#include "ComparisonGeometry.h"
#include "PhotoGrouper.h"
#include "PhotoImageCache.h"

#include <QHash>
#include <QWidget>

#include <optional>

class GroupView : public QWidget
{
    Q_OBJECT

public:
    explicit GroupView(PhotoImageCache& images, QWidget* parent = nullptr);

    void setPhotos(const QList<PhotoRecord>* photos);
    void setGroup(const PhotoGroup& group);
    ImageLevel levelForGroupSize(qsizetype photoCount) const;

    void selectNextPhoto();
    void selectPreviousPhoto();
    void toggleSingleMode();
    void toggleActualSize();
    void resetZoom();

signals:
    void currentPhotoChanged(qsizetype photoIndex, qsizetype position, qsizetype count);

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

    static constexpr int tileSpacing = 6;
    static constexpr int maximumFullResolutionTiles = 9;
    static constexpr double wheelZoomStep = 1.25;
    static constexpr double defaultAspectRatio = 4.0 / 3.0;

    PhotoImageCache& m_images;
    const QList<PhotoRecord>* m_photos = nullptr;
    QList<qsizetype> m_photoIndexes;
    qsizetype m_currentPosition = 0;
    bool m_singleMode = false;
    ZoomState m_zoom;
    std::optional<Tile> m_dragTile;
    QPoint m_lastDragPosition;
    QHash<qsizetype, FittedImage> m_fittedImages;

    QList<Tile> tiles() const;
    std::optional<Tile> tileAt(const QPoint& point) const;
    Tile currentTile() const;
    QSizeF imageSize(qsizetype photoIndex) const;
    ImageLevel neededLevel(const QRectF& display, qsizetype tileCount) const;
    void requestVisibleImages();
    void setCurrentPosition(qsizetype position);
    void zoomAt(const QPoint& point, double zoom);
    void updateCursor();
    void onImageReady(qsizetype photoIndex);

    void paintTile(QPainter& painter, const Tile& tile, qsizetype tileCount);
    void paintImage(QPainter& painter, const Tile& tile, qsizetype tileCount);
    void paintCaption(QPainter& painter, const Tile& tile) const;
    QImage fittedImage(qsizetype photoIndex, const QImage& source, const QSize& size);
};
