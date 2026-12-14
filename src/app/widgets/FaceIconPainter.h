#pragma once

#include <QColor>
#include <QRectF>

class QPainter;

class FaceIconPainter
{
public:
    enum class Eyes { Open, Closed };

    static void paint(QPainter& painter, const QRectF& rect, const QColor& color, Eyes eyes);

private:
    static constexpr double strokePerSide = 0.1;
    static constexpr double eyeHeight = 0.42;
    static constexpr double eyeSpacing = 0.15;
    static constexpr double openEyeRadius = 0.09;
    static constexpr double closedEyeWidth = 0.2;
    static constexpr double mouthTop = 0.5;
    static constexpr double mouthWidth = 0.4;
    static constexpr double mouthHeight = 0.2;
};
