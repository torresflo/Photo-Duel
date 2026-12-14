#pragma once

#include <QByteArray>
#include <QList>
#include <QRectF>

#include <optional>

struct FaceRegion
{
    QRectF box;
    double sharpness = 0.0;
    double eyeOpenness = 0.0;
    double eyeBrightness = 0.0;
    double eyeTint = 0.0;

    bool operator==(const FaceRegion& other) const = default;
};

class FaceAnalysis
{
public:
    QList<FaceRegion> faces;

    static std::optional<FaceAnalysis> fromBytes(const QByteArray& bytes);

    QByteArray toBytes() const;
    std::optional<double> sharpness() const;

    bool operator==(const FaceAnalysis& other) const = default;

private:
    static constexpr qsizetype valuesPerFace = 8;
};
