#pragma once

#include "culling/Decision.h"
#include "widgets/ChipPainter.h"

#include <QRect>
#include <QRectF>
#include <QString>

#include <optional>

class QPainter;
class QPalette;

struct TileOverlay
{
    bool isSelected = false;
    bool isFaded = false;
    bool showsLabels = true;
    int photoNumber = 0;
    bool isSuggested = false;
    bool isLocked = false;
    Decision decision = Decision::Undecided;
    double decisionScale = 1.0;
    QString fileName;
    double offsetSeconds = 0.0;
    std::optional<double> relativeSharpness;
    bool comparesFaces = false;
    bool hasClosedEyes = false;
    std::optional<int> zoomPercent;
};

class TileOverlayPainter
{
public:
    TileOverlayPainter(QPainter& painter, const QPalette& palette);

    void paint(const QRect& imageRect, const TileOverlay& overlay);

private:
    static constexpr int fadeAlpha = 160;
    static constexpr int selectionWidth = 3;
    static constexpr int selectionGap = 2;
    static constexpr int keptBorderWidth = 5;
    static constexpr double outlineRadius = 4.0;
    static constexpr int margin = 8;
    static constexpr int badgeDiameter = 28;
    static constexpr int sharpnessBarWidth = 36;
    static constexpr int sharpnessBarHeight = 4;
    static constexpr int minimumWidthForInformation = 160;

    QPainter& m_painter;
    const QPalette& m_palette;

    void paintFade(const QRect& imageRect);
    void paintKeptBorder(const QRect& imageRect);
    void paintSelection(const QRect& imageRect);
    void paintOutline(const QRectF& rect, const QColor& color, double width);
    void paintLabels(const QRect& imageRect, const TileOverlay& overlay);
    void paintTopChips(const QRect& imageRect, const TileOverlay& overlay);
    void paintZoomChip(const QRect& imageRect, int zoomPercent);
    void paintDecisionBadge(const QRect& imageRect, Decision decision, double scale);
    void paintInformation(const QRect& imageRect, const TileOverlay& overlay);
    void paintClosedEyesChip(const QPoint& position);
    void paintSharpnessBar(const QRect& rect, double relativeSharpness);
    static ChipPainter::Style chipStyle();
    static ChipPainter::Style suggestionChipStyle();
    static ChipPainter::Style warningChipStyle();
    static QColor informationBackground(Decision decision);
    static QString informationText(const TileOverlay& overlay);
};
