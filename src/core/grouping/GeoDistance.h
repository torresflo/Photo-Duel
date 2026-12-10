#pragma once

#include "metadata/PhotoMetadata.h"

class GeoDistance
{
public:
    static double metersBetween(const GeoPosition& first, const GeoPosition& second);

private:
    static constexpr double earthRadiusMeters = 6371008.8;
};
