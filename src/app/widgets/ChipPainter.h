#pragma once

#include <QColor>
#include <QRect>
#include <QString>

class QFontMetrics;
class QPainter;

class ChipPainter
{
public:
    struct Style
    {
        QColor background;
        QColor border;
        QColor text;
    };

    static QSize size(const QFontMetrics& metrics, const QString& text);
    static void paint(QPainter& painter, const QRect& rect, const QString& text, const Style& style);

private:
    static constexpr int horizontalPadding = 6;
    static constexpr int verticalPadding = 2;
    static constexpr double radius = 4.0;
};
