#pragma once

#include <QDateTime>
#include <QSize>
#include <QString>

#include <optional>

struct GeoPosition
{
    double latitude = 0.0;
    double longitude = 0.0;
};

struct ByteRange
{
    qint64 offset = 0;
    qint64 length = 0;
};

struct PhotoMetadata
{
    std::optional<QDateTime> captureTime;
    std::optional<GeoPosition> position;
    QString cameraMake;
    QString cameraModel;
    QString lensModel;
    int orientation = 1;
    QSize pixelSize;
    std::optional<double> exposureTimeSeconds;
    std::optional<double> apertureFNumber;
    std::optional<int> isoSensitivity;
    std::optional<double> focalLengthMillimeters;
    std::optional<double> equivalentFocalLengthMillimeters;
    std::optional<double> digitalZoomRatio;
    std::optional<ByteRange> embeddedThumbnail;
};
