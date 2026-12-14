#pragma once

#include <QImage>
#include <QList>

class SharpnessEstimator
{
public:
    static constexpr int analyzedLongSide = 1024;

    double score(const QImage& image) const;
    QList<double> tileVariances(const QImage& image) const;
    double laplacianVariance(const QImage& image) const;

private:
    static constexpr int tileColumns = 8;
    static constexpr int tileRows = 6;
    static constexpr double sharpestTileFraction = 0.25;

    QList<int> laplacian(const QImage& grayscale) const;
    double variance(const QList<int>& values, int width, const QRect& tile) const;
};
