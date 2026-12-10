#pragma once

#include <QByteArray>
#include <QImage>

#include <array>
#include <optional>

class ColorHistogram
{
public:
    static constexpr int hueBinCount = 12;
    static constexpr int saturationBinCount = 2;
    static constexpr int binCount = hueBinCount * saturationBinCount + 1;
    static constexpr int totalWeight = 10000;

    static ColorHistogram fromImage(const QImage& image);
    static std::optional<ColorHistogram> fromBytes(const QByteArray& bytes);

    QByteArray toBytes() const;
    int differencePercent(const ColorHistogram& other) const;
    quint16 weight(int bin) const;

    bool operator==(const ColorHistogram& other) const = default;

private:
    struct Ramp
    {
        double start = 0.0;
        double end = 0.0;

        double share(double value) const;
    };

    static constexpr Ramp colorfulSaturation{0.10, 0.25};
    static constexpr Ramp colorfulValue{0.10, 0.25};
    static constexpr Ramp highSaturation{0.40, 0.60};
    static constexpr int neutralBin = binCount - 1;

    std::array<quint16, binCount> m_weights{};

    static void addPixel(std::array<double, binCount>& weights, QRgb pixel);
    static void addHue(std::array<double, binCount>& weights, int firstBin, double hue, double weight);
    static ColorHistogram normalized(const std::array<double, binCount>& weights);
};
