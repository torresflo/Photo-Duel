#pragma once

#include "analysis/PhotoRecord.h"

#include <QString>

class PhotoDescription
{
public:
    static QString summary(const PhotoRecord& photo);
    static QString exposure(const PhotoMetadata& metadata);

private:
    static QString exposureTime(double seconds);
};
