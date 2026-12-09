#pragma once

#include <QImage>
#include <QList>

class PerceptualHasher
{
public:
    PerceptualHasher();

    quint64 hash(const QImage& image) const;
    static int distance(quint64 first, quint64 second);

private:
    static constexpr int sampleSize = 32;
    static constexpr int lowFrequencySize = 8;

    QList<double> m_cosineTable;

    QList<double> grayscaleSamples(const QImage& image) const;
    QList<double> lowFrequencyCoefficients(const QList<double>& samples) const;
    double cosine(int frequency, int position) const;
};
