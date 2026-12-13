#include "analysis/PhotoDescription.h"

#include <QLocale>
#include <QStringList>

#include <cmath>

QString PhotoDescription::summary(const PhotoRecord& photo)
{
    QStringList parts{photo.fileName()};
    const QSize pixelSize = photo.orientedPixelSize();
    if (!pixelSize.isEmpty())
        parts.append(QString("%1 × %2").arg(pixelSize.width()).arg(pixelSize.height()));
    parts.append(QLocale().formattedDataSize(photo.file.size));
    const QString exposureText = exposure(photo.metadata);
    if (!exposureText.isEmpty())
        parts.append(exposureText);
    return parts.join(" · ");
}

QString PhotoDescription::exposure(const PhotoMetadata& metadata)
{
    QStringList parts;
    if (metadata.exposureTimeSeconds && *metadata.exposureTimeSeconds > 0)
        parts.append(exposureTime(*metadata.exposureTimeSeconds));
    if (metadata.apertureFNumber)
        parts.append(QString("f/%1").arg(*metadata.apertureFNumber, 0, 'f', 1));
    if (metadata.isoSensitivity)
        parts.append(QString("ISO %1").arg(*metadata.isoSensitivity));
    if (metadata.focalLengthMillimeters)
        parts.append(QString("%1 mm").arg(*metadata.focalLengthMillimeters, 0, 'f', 1));
    return parts.join(" · ");
}

QString PhotoDescription::exposureTime(double seconds)
{
    if (seconds < 1.0)
        return QString("1/%1 s").arg(std::round(1.0 / seconds));
    return QString("%1 s").arg(seconds, 0, 'f', 1);
}
