#pragma once

#include <QtGlobal>

struct GroupingParameters
{
    qint64 maximumTimeGapMilliseconds = 10000;
    bool comparesWholeTimeWindow = true;
    bool splitsByDistance = true;
    double maximumDistanceMeters = 30.0;
    bool splitsByZoom = true;
    double maximumZoomRatio = 1.3;
    bool splitsByOrientation = true;
    int squareTolerancePercent = 5;
    bool splitsByCamera = true;
    bool splitsByLens = true;
    bool splitsByHashDistance = true;
    int maximumHashDistance = 30;
    bool splitsByColorDifference = true;
    int maximumColorDifferencePercent = 40;
    bool groupsExactDuplicates = true;
};
