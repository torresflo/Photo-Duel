#include "grouping/GeoDistance.h"

#include <QtMath>

double GeoDistance::metersBetween(const GeoPosition& first, const GeoPosition& second)
{
    const double latitudeDelta = qDegreesToRadians(second.latitude - first.latitude);
    const double longitudeDelta = qDegreesToRadians(second.longitude - first.longitude);
    const double sinLatitude = std::sin(latitudeDelta / 2.0);
    const double sinLongitude = std::sin(longitudeDelta / 2.0);
    const double haversine = sinLatitude * sinLatitude
        + std::cos(qDegreesToRadians(first.latitude)) * std::cos(qDegreesToRadians(second.latitude)) * sinLongitude
            * sinLongitude;
    return 2.0 * earthRadiusMeters * std::asin(std::min(1.0, std::sqrt(haversine)));
}
