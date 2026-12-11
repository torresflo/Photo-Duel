#pragma once

#include "culling/Decision.h"
#include "widgets/ChipPainter.h"

#include <QRect>
#include <QString>

#include <optional>

class QPainter;

struct TileOverlay
{
    std::optional<int> shortcutNumber;
    bool isSuggested = false;
    bool isLocked = false;
    Decision decision = Decision::Undecided;
    double decisionScale = 1.0;
    QString fileName;
    double offsetSeconds = 0.0;
    std::optional<double> relativeSharpness;
    std::optional<int> zoomPercent;
};

class TileOverlayPainter
{
public:
    explicit TileOverlayPainter(QPainter& painter);

    void paint(const QRect& imageRect, const TileOverlay& overlay);

private:
    static constexpr int margin = 8;
    static constexpr int badgeDiameter = 28;
    static constexpr int sharpnessBarWidth = 36;
    static constexpr int sharpnessBarHeight = 4;
    static constexpr int minimumWidthForInformation = 160;

    QPainter& m_painter;

    void paintTopChips(const QRect& imageRect, const TileOverlay& overlay);
    void paintZoomChip(const QRect& imageRect, int zoomPercent);
    void paintDecisionBadge(const QRect& imageRect, Decision decision, double scale);
    void paintInformation(const QRect& imageRect, const TileOverlay& overlay);
    void paintSharpnessBar(const QRect& rect, double relativeSharpness);
    static ChipPainter::Style chipStyle();
    static ChipPainter::Style suggestionChipStyle();
    static QColor informationBackground(Decision decision);
    static QString informationText(const TileOverlay& overlay);
};
