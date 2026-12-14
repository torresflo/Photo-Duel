#include "imaging/SharpnessEstimator.h"

#include <algorithm>
#include <functional>
#include <numeric>

double SharpnessEstimator::score(const QImage& image) const
{
    QList<double> variances = tileVariances(image);
    if (variances.isEmpty())
        return 0.0;
    std::sort(variances.begin(), variances.end(), std::greater<>());
    const qsizetype sharpestCount = std::max<qsizetype>(1, std::llround(variances.size() * sharpestTileFraction));
    return std::accumulate(variances.cbegin(), variances.cbegin() + sharpestCount, 0.0) / sharpestCount;
}

QList<double> SharpnessEstimator::tileVariances(const QImage& image) const
{
    if (image.width() < tileColumns * 3 || image.height() < tileRows * 3)
        return {};
    const QImage grayscale = image.convertToFormat(QImage::Format_Grayscale8);
    const QList<int> response = laplacian(grayscale);
    const int tileWidth = grayscale.width() / tileColumns;
    const int tileHeight = grayscale.height() / tileRows;

    QList<double> variances;
    for (int row = 0; row < tileRows; ++row) {
        for (int column = 0; column < tileColumns; ++column)
            variances.append(variance(response, grayscale.width(), QRect(column * tileWidth, row * tileHeight, tileWidth, tileHeight)));
    }
    return variances;
}

double SharpnessEstimator::laplacianVariance(const QImage& image) const
{
    if (image.width() < 3 || image.height() < 3)
        return 0.0;
    const QImage grayscale = image.convertToFormat(QImage::Format_Grayscale8);
    return variance(laplacian(grayscale), grayscale.width(), grayscale.rect());
}

QList<int> SharpnessEstimator::laplacian(const QImage& grayscale) const
{
    const int width = grayscale.width();
    const int height = grayscale.height();
    QList<int> response(qsizetype(width) * height, 0);
    for (int y = 1; y < height - 1; ++y) {
        const uchar* above = grayscale.constScanLine(y - 1);
        const uchar* line = grayscale.constScanLine(y);
        const uchar* below = grayscale.constScanLine(y + 1);
        int* output = response.data() + qsizetype(y) * width;
        for (int x = 1; x < width - 1; ++x)
            output[x] = 4 * line[x] - line[x - 1] - line[x + 1] - above[x] - below[x];
    }
    return response;
}

double SharpnessEstimator::variance(const QList<int>& values, int width, const QRect& tile) const
{
    // Image borders have no Laplacian response: they are excluded from every tile.
    const QRect inner = tile.intersected(QRect(1, 1, width - 2, values.size() / width - 2));
    double sum = 0.0;
    double sumOfSquares = 0.0;
    for (int y = inner.top(); y <= inner.bottom(); ++y) {
        const int* line = values.constData() + qsizetype(y) * width;
        for (int x = inner.left(); x <= inner.right(); ++x) {
            sum += line[x];
            sumOfSquares += double(line[x]) * line[x];
        }
    }
    const double count = double(inner.width()) * inner.height();
    const double mean = sum / count;
    return sumOfSquares / count - mean * mean;
}
