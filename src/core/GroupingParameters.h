#pragma once

#include <QtGlobal>

struct GroupingParameters
{
    qint64 maximumTimeGapMilliseconds = 10000;
    double maximumDistanceMeters = 30.0;
    int maximumHashDistance = 30;
    int maximumColorDifferencePercent = 40;
    double maximumZoomRatio = 1.3;
    bool splitsOrientations = true;
    bool splitsCamerasAndLenses = true;
};
