#include "imaging/PerceptualHasher.h"

#include <QtMath>

#include <algorithm>
#include <bit>

PerceptualHasher::PerceptualHasher()
    : m_cosineTable(lowFrequencySize * sampleSize)
{
    for (int frequency = 0; frequency < lowFrequencySize; ++frequency) {
        for (int position = 0; position < sampleSize; ++position)
            m_cosineTable[frequency * sampleSize + position]
                = std::cos((2 * position + 1) * frequency * M_PI / (2.0 * sampleSize));
    }
}

quint64 PerceptualHasher::hash(const QImage& image) const
{
    if (image.isNull())
        return 0;
    const QList<double> coefficients = lowFrequencyCoefficients(grayscaleSamples(image));

    QList<double> alternatingCoefficients = coefficients.sliced(1);
    std::nth_element(alternatingCoefficients.begin(),
                     alternatingCoefficients.begin() + alternatingCoefficients.size() / 2,
                     alternatingCoefficients.end());
    const double median = alternatingCoefficients[alternatingCoefficients.size() / 2];

    quint64 bits = 0;
    for (qsizetype index = 0; index < coefficients.size(); ++index) {
        if (coefficients[index] > median)
            bits |= quint64(1) << index;
    }
    return bits;
}

int PerceptualHasher::distance(quint64 first, quint64 second)
{
    return std::popcount(first ^ second);
}

QList<double> PerceptualHasher::grayscaleSamples(const QImage& image) const
{
    const QImage small = image.scaled(sampleSize, sampleSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_Grayscale8);
    QList<double> samples;
    samples.reserve(sampleSize * sampleSize);
    for (int y = 0; y < sampleSize; ++y) {
        const uchar* line = small.constScanLine(y);
        for (int x = 0; x < sampleSize; ++x)
            samples.append(line[x]);
    }
    return samples;
}

QList<double> PerceptualHasher::lowFrequencyCoefficients(const QList<double>& samples) const
{
    QList<double> rowTransformed(sampleSize * lowFrequencySize, 0.0);
    for (int y = 0; y < sampleSize; ++y) {
        for (int u = 0; u < lowFrequencySize; ++u) {
            double sum = 0.0;
            for (int x = 0; x < sampleSize; ++x)
                sum += samples[y * sampleSize + x] * cosine(u, x);
            rowTransformed[y * lowFrequencySize + u] = sum;
        }
    }

    QList<double> coefficients(lowFrequencySize * lowFrequencySize, 0.0);
    for (int v = 0; v < lowFrequencySize; ++v) {
        for (int u = 0; u < lowFrequencySize; ++u) {
            double sum = 0.0;
            for (int y = 0; y < sampleSize; ++y)
                sum += rowTransformed[y * lowFrequencySize + u] * cosine(v, y);
            coefficients[v * lowFrequencySize + u] = sum;
        }
    }
    return coefficients;
}

double PerceptualHasher::cosine(int frequency, int position) const
{
    return m_cosineTable[frequency * sampleSize + position];
}
