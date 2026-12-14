#include "widgets/FaceIconPainter.h"

#include <QPainter>

void FaceIconPainter::paint(QPainter& painter, const QRectF& rect, const QColor& color, Eyes eyes)
{
    // A round face drawn in proportions of its side: open eyes are dots, closed ones are lowered lids.
    const double side = std::min(rect.width(), rect.height());
    const double stroke = side * strokePerSide;
    QRectF face(0, 0, side - stroke, side - stroke);
    face.moveCenter(rect.center());
    const auto at = [&face](double x, double y) {
        return QPointF(face.left() + x * face.width(), face.top() + y * face.height());
    };

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, stroke, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(face);
    for (const double x : {0.5 - eyeSpacing, 0.5 + eyeSpacing}) {
        const QPointF center = at(x, eyeHeight);
        if (eyes == Eyes::Open) {
            painter.save();
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawEllipse(center, openEyeRadius * face.width(), openEyeRadius * face.width());
            painter.restore();
        } else {
            const double halfWidth = closedEyeWidth * face.width() / 2.0;
            QRectF lid(center.x() - halfWidth, center.y() - halfWidth, 2 * halfWidth, 2 * halfWidth);
            painter.drawArc(lid, 200 * 16, 140 * 16);
        }
    }
    const QRectF mouth(at(0.5 - mouthWidth / 2, mouthTop), QSizeF(mouthWidth * face.width(), mouthHeight * face.height()));
    painter.drawArc(mouth, 200 * 16, 140 * 16);
    painter.restore();
}
