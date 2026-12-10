#include "widgets/ChipPainter.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

QSize ChipPainter::size(const QFontMetrics& metrics, const QString& text)
{
    const int height = metrics.height() + 2 * verticalPadding;
    return QSize(std::max(height, metrics.horizontalAdvance(text) + 2 * horizontalPadding), height);
}

void ChipPainter::paint(QPainter& painter, const QRect& rect, const QString& text, const Style& style)
{
    QPainterPath path;
    path.addRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(style.border, 1));
    painter.setBrush(style.background);
    painter.drawPath(path);
    painter.setPen(style.text);
    painter.drawText(rect, Qt::AlignCenter, text);
    painter.restore();
}
