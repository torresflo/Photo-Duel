#include "widgets/TileOverlayPainter.h"

#include "theme/Theme.h"
#include "widgets/ChipPainter.h"
#include "widgets/FaceIconPainter.h"

#include <QCoreApplication>

#include <QPainter>
#include <QPalette>
#include <QPainterPath>

TileOverlayPainter::TileOverlayPainter(QPainter& painter, const QPalette& palette)
    : m_painter(painter)
    , m_palette(palette)
{
}

void TileOverlayPainter::paint(const QRect& imageRect, const TileOverlay& overlay)
{
    if (overlay.isFaded)
        paintFade(imageRect);
    if (overlay.decision == Decision::Keep)
        paintKeptBorder(imageRect);
    if (overlay.isSelected)
        paintSelection(imageRect);
    if (overlay.showsLabels)
        paintLabels(imageRect, overlay);
}

void TileOverlayPainter::paintFade(const QRect& imageRect)
{
    QColor fade = m_palette.color(QPalette::Window);
    fade.setAlpha(fadeAlpha);
    m_painter.fillRect(imageRect, fade);
}

void TileOverlayPainter::paintKeptBorder(const QRect& imageRect)
{
    const double inset = keptBorderWidth / 2.0;
    paintOutline(QRectF(imageRect).adjusted(inset, inset, -inset, -inset), Theme::keepColor(), keptBorderWidth);
}

void TileOverlayPainter::paintSelection(const QRect& imageRect)
{
    const double outset = selectionGap + selectionWidth / 2.0;
    paintOutline(QRectF(imageRect).adjusted(-outset, -outset, outset, outset), m_palette.color(QPalette::Highlight),
                 selectionWidth);
}

void TileOverlayPainter::paintOutline(const QRectF& rect, const QColor& color, double width)
{
    m_painter.save();
    m_painter.setRenderHint(QPainter::Antialiasing);
    m_painter.setPen(QPen(color, width));
    m_painter.setBrush(Qt::NoBrush);
    m_painter.drawRoundedRect(rect, outlineRadius, outlineRadius);
    m_painter.restore();
}

void TileOverlayPainter::paintLabels(const QRect& imageRect, const TileOverlay& overlay)
{
    const QFont baseFont = m_painter.font();
    m_painter.save();
    m_painter.setClipRect(imageRect);
    m_painter.setRenderHint(QPainter::Antialiasing);
    paintTopChips(imageRect, overlay);
    paintDecisionBadge(imageRect, overlay.decision, overlay.decisionScale);
    m_painter.setFont(baseFont);
    if (imageRect.width() >= minimumWidthForInformation) {
        paintInformation(imageRect, overlay);
        if (overlay.zoomPercent)
            paintZoomChip(imageRect, *overlay.zoomPercent);
    }
    m_painter.restore();
}

void TileOverlayPainter::paintZoomChip(const QRect& imageRect, int zoomPercent)
{
    const QString text = QString("%1 %").arg(zoomPercent);
    const QSize size = ChipPainter::size(m_painter.fontMetrics(), text) + QSize(8, 0);
    const QRect rect(imageRect.center().x() - size.width() / 2, imageRect.top() + margin, size.width(), size.height());
    ChipPainter::paint(m_painter, rect, text, chipStyle());
}

void TileOverlayPainter::paintTopChips(const QRect& imageRect, const TileOverlay& overlay)
{
    QFont font = m_painter.font();
    font.setBold(true);
    m_painter.setFont(font);
    QPoint position = imageRect.topLeft() + QPoint(margin, margin);
    const QString numberText = QString::number(overlay.photoNumber);
    const QRect numberRect(position, ChipPainter::size(m_painter.fontMetrics(), numberText));
    ChipPainter::paint(m_painter, numberRect, numberText, chipStyle());
    position.rx() += numberRect.width() + margin / 2;
    if (overlay.isSuggested) {
        const QString text = "★";
        const QRect rect(position, ChipPainter::size(m_painter.fontMetrics(), text));
        ChipPainter::paint(m_painter, rect, text, suggestionChipStyle());
        position.rx() += rect.width() + margin / 2;
    }
    if (overlay.isLocked) {
        const QString text = "🔒";
        const QRect rect(position, ChipPainter::size(m_painter.fontMetrics(), text));
        ChipPainter::paint(m_painter, rect, text, chipStyle());
        position.rx() += rect.width() + margin / 2;
    }
    if (overlay.hasClosedEyes)
        paintClosedEyesChip(position);
}

void TileOverlayPainter::paintClosedEyesChip(const QPoint& position)
{
    // The face icon with lowered lids, then its label, on one warning chip.
    const QString text = QCoreApplication::translate("TileOverlayPainter", "Eyes closed");
    const QFontMetrics metrics = m_painter.fontMetrics();
    const QSize textSize = ChipPainter::size(metrics, text);
    const int iconSide = textSize.height() - 4;
    const QRect rect(position, QSize(textSize.width() + iconSide + 2, textSize.height()));
    ChipPainter::paint(m_painter, rect, QString(), warningChipStyle());
    FaceIconPainter::paint(m_painter, QRectF(rect.left() + 5, rect.top() + 2, iconSide, iconSide), Qt::white,
                           FaceIconPainter::Eyes::Closed);
    m_painter.setPen(Qt::white);
    m_painter.drawText(rect.adjusted(iconSide + 2, 0, 0, 0), Qt::AlignCenter, text);
}

void TileOverlayPainter::paintDecisionBadge(const QRect& imageRect, Decision decision, double scale)
{
    if (decision == Decision::Undecided)
        return;
    const double radius = badgeDiameter / 2.0 * scale;
    const QPointF center(imageRect.right() - margin - badgeDiameter / 2.0, imageRect.top() + margin + badgeDiameter / 2.0);
    m_painter.setPen(QPen(QColor(0, 0, 0, 90), 1));
    m_painter.setBrush(decision == Decision::Keep ? Theme::keepColor() : Theme::rejectColor());
    m_painter.drawEllipse(center, radius, radius);

    QFont font = m_painter.font();
    font.setBold(true);
    font.setPixelSize(std::max(1, qRound(radius)));
    m_painter.setFont(font);
    m_painter.setPen(Qt::white);
    const QRectF badge(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius);
    m_painter.drawText(badge, Qt::AlignCenter, decision == Decision::Keep ? "✔" : "✖");
}

void TileOverlayPainter::paintInformation(const QRect& imageRect, const TileOverlay& overlay)
{
    const QFontMetrics metrics = m_painter.fontMetrics();
    const int padding = 6;
    const QString sharpnessText = overlay.relativeSharpness ? QString("%1 %").arg(qRound(*overlay.relativeSharpness * 100)) : QString();
    const int iconSide = metrics.height() + padding - 4;
    const int iconWidth = overlay.comparesFaces ? iconSide + padding : 0;
    const int sharpnessWidth = overlay.relativeSharpness
                                   ? 2 * padding + iconWidth + sharpnessBarWidth + padding / 2 + metrics.horizontalAdvance(sharpnessText)
                                   : 0;
    const int availableTextWidth = imageRect.width() - 2 * margin - 2 * padding - sharpnessWidth;
    const QString text = metrics.elidedText(informationText(overlay), Qt::ElideMiddle, availableTextWidth);
    const QSize size(metrics.horizontalAdvance(text) + 2 * padding + sharpnessWidth, metrics.height() + padding);
    const QRect pill(imageRect.left() + margin, imageRect.bottom() - margin - size.height(), size.width(), size.height());

    QPainterPath path;
    path.addRoundedRect(pill, 6, 6);
    m_painter.fillPath(path, informationBackground(overlay.decision));
    m_painter.setPen(Qt::white);
    const QRect textRect = pill.adjusted(padding, 0, -padding - sharpnessWidth, 0);
    m_painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);
    if (!overlay.relativeSharpness)
        return;
    if (overlay.comparesFaces)
        FaceIconPainter::paint(m_painter, QRectF(textRect.right() + 2 * padding, pill.top() + 2, iconSide, iconSide), Qt::white,
                               FaceIconPainter::Eyes::Open);
    const QRect bar(textRect.right() + 2 * padding + iconWidth, pill.center().y() - sharpnessBarHeight / 2 + 1,
                    sharpnessBarWidth, sharpnessBarHeight);
    paintSharpnessBar(bar, *overlay.relativeSharpness);
    const QRect percentRect(bar.right() + padding / 2, pill.top(), pill.right() - padding - bar.right(), pill.height());
    m_painter.setPen(Qt::white);
    m_painter.drawText(percentRect, Qt::AlignRight | Qt::AlignVCenter, sharpnessText);
}

void TileOverlayPainter::paintSharpnessBar(const QRect& rect, double relativeSharpness)
{
    QPainterPath track;
    track.addRoundedRect(rect, sharpnessBarHeight / 2.0, sharpnessBarHeight / 2.0);
    m_painter.fillPath(track, QColor(255, 255, 255, 60));
    QRect filled = rect;
    filled.setWidth(qRound(rect.width() * std::clamp(relativeSharpness, 0.0, 1.0)));
    QPainterPath value;
    value.addRoundedRect(filled, sharpnessBarHeight / 2.0, sharpnessBarHeight / 2.0);
    m_painter.fillPath(value, QColor(255, 255, 255, 220));
}

ChipPainter::Style TileOverlayPainter::chipStyle()
{
    return ChipPainter::Style{QColor(0, 0, 0, 160), QColor(255, 255, 255, 90), Qt::white};
}

ChipPainter::Style TileOverlayPainter::warningChipStyle()
{
    const QColor orange(234, 88, 12);
    return ChipPainter::Style{orange, orange, Qt::white};
}

ChipPainter::Style TileOverlayPainter::suggestionChipStyle()
{
    const QColor gold(245, 197, 66);
    return ChipPainter::Style{gold, gold, QColor(40, 30, 0)};
}

QColor TileOverlayPainter::informationBackground(Decision decision)
{
    switch (decision) {
    case Decision::Keep:
        return Theme::keepColor();
    case Decision::Reject:
        return Theme::rejectColor();
    case Decision::Undecided:
        break;
    }
    return QColor(0, 0, 0, 170);
}

QString TileOverlayPainter::informationText(const TileOverlay& overlay)
{
    return QString("%1   +%2 s").arg(overlay.fileName).arg(overlay.offsetSeconds, 0, 'f', 2);
}
