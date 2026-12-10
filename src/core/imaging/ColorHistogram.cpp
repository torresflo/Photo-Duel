#include "imaging/ColorHistogram.h"

#include <QColor>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <numeric>

ColorHistogram ColorHistogram::fromImage(const QImage& image)
{
    std::array<double, binCount> weights{};
    const QImage pixels = image.convertToFormat(QImage::Format_RGB32);
    for (int y = 0; y < pixels.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(pixels.constScanLine(y));
        for (int x = 0; x < pixels.width(); ++x)
            addPixel(weights, line[x]);
    }
    return normalized(weights);
}

std::optional<ColorHistogram> ColorHistogram::fromBytes(const QByteArray& bytes)
{
    if (bytes.size() != binCount * qsizetype(sizeof(quint16)))
        return std::nullopt;
    ColorHistogram histogram;
    for (int bin = 0; bin < binCount; ++bin)
        histogram.m_weights[bin] = qFromLittleEndian<quint16>(bytes.constData() + bin * sizeof(quint16));
    return histogram;
}

QByteArray ColorHistogram::toBytes() const
{
    QByteArray bytes(binCount * qsizetype(sizeof(quint16)), Qt::Uninitialized);
    for (int bin = 0; bin < binCount; ++bin)
        qToLittleEndian(m_weights[bin], bytes.data() + bin * sizeof(quint16));
    return bytes;
}

int ColorHistogram::differencePercent(const ColorHistogram& other) const
{
    int sum = 0;
    for (int bin = 0; bin < binCount; ++bin)
        sum += std::abs(int(m_weights[bin]) - int(other.m_weights[bin]));
    // Each moved weight is counted twice: once where it left, once where it arrived.
    return qRound(100.0 * sum / (2.0 * totalWeight));
}

quint16 ColorHistogram::weight(int bin) const
{
    return m_weights[bin];
}

double ColorHistogram::Ramp::share(double value) const
{
    return std::clamp((value - start) / (end - start), 0.0, 1.0);
}

void ColorHistogram::addPixel(std::array<double, binCount>& weights, QRgb pixel)
{
    // Every boundary is a ramp, not a step: a slight change of exposure or white balance
    // moves a little weight between neighboring bins instead of whole pixels.
    float hue = 0.0f;
    float saturation = 0.0f;
    float value = 0.0f;
    QColor(pixel).getHsvF(&hue, &saturation, &value);
    const double colorful = hue < 0.0f ? 0.0 : colorfulSaturation.share(saturation) * colorfulValue.share(value);
    weights[neutralBin] += 1.0 - colorful;
    if (colorful == 0.0)
        return;
    const double highShare = highSaturation.share(saturation);
    addHue(weights, 0, hue, colorful * (1.0 - highShare));
    addHue(weights, hueBinCount, hue, colorful * highShare);
}

void ColorHistogram::addHue(std::array<double, binCount>& weights, int firstBin, double hue, double weight)
{
    const double position = hue * hueBinCount - 0.5;
    const double lowerPosition = std::floor(position);
    const double upperShare = position - lowerPosition;
    const int lowerBin = (int(lowerPosition) + hueBinCount) % hueBinCount;
    const int upperBin = (lowerBin + 1) % hueBinCount;
    weights[firstBin + lowerBin] += weight * (1.0 - upperShare);
    weights[firstBin + upperBin] += weight * upperShare;
}

ColorHistogram ColorHistogram::normalized(const std::array<double, binCount>& weights)
{
    ColorHistogram histogram;
    const double total = std::accumulate(weights.cbegin(), weights.cend(), 0.0);
    if (total <= 0.0)
        return histogram;
    for (int bin = 0; bin < binCount; ++bin)
        histogram.m_weights[bin] = static_cast<quint16>(std::lround(weights[bin] * totalWeight / total));
    return histogram;
}
