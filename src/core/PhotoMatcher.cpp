#include "PhotoMatcher.h"

#include "GeoDistance.h"
#include "PerceptualHasher.h"

#include <cmath>

PhotoMatcher::PhotoMatcher(const GroupingParameters& parameters)
    : m_parameters(parameters)
{
}

bool PhotoMatcher::matches(const PhotoRecord& first, const PhotoRecord& second) const
{
    return haveSameFrameShape(first, second) && haveSameCameraAndLens(first.metadata, second.metadata)
        && haveSimilarZoom(first.metadata, second.metadata) && haveSimilarStructure(first, second)
        && haveSimilarColors(first, second) && areClose(first.metadata, second.metadata);
}

bool PhotoMatcher::haveSameFrameShape(const PhotoRecord& first, const PhotoRecord& second) const
{
    if (!m_parameters.splitsOrientations)
        return true;
    const auto firstShape = frameShape(first);
    const auto secondShape = frameShape(second);
    return !firstShape || !secondShape || *firstShape == *secondShape;
}

bool PhotoMatcher::haveSameCameraAndLens(const PhotoMetadata& first, const PhotoMetadata& second) const
{
    if (!m_parameters.splitsCamerasAndLenses)
        return true;
    return !areKnownAndDifferent(first.cameraMake, second.cameraMake)
        && !areKnownAndDifferent(first.cameraModel, second.cameraModel)
        && !areKnownAndDifferent(first.lensModel, second.lensModel);
}

bool PhotoMatcher::haveSimilarZoom(const PhotoMetadata& first, const PhotoMetadata& second) const
{
    const auto zoom = zoomRatio(first, second);
    return !zoom || *zoom <= m_parameters.maximumZoomRatio;
}

bool PhotoMatcher::areClose(const PhotoMetadata& first, const PhotoMetadata& second) const
{
    return !first.position || !second.position
        || GeoDistance::metersBetween(*first.position, *second.position) <= m_parameters.maximumDistanceMeters;
}

bool PhotoMatcher::haveSimilarStructure(const PhotoRecord& first, const PhotoRecord& second) const
{
    return !first.perceptualHash || !second.perceptualHash
        || PerceptualHasher::distance(*first.perceptualHash, *second.perceptualHash) <= m_parameters.maximumHashDistance;
}

bool PhotoMatcher::haveSimilarColors(const PhotoRecord& first, const PhotoRecord& second) const
{
    return !first.colorHistogram || !second.colorHistogram
        || first.colorHistogram->differencePercent(*second.colorHistogram) <= m_parameters.maximumColorDifferencePercent;
}

std::optional<PhotoMatcher::FrameShape> PhotoMatcher::frameShape(const PhotoRecord& photo)
{
    const QSize size = photo.orientedPixelSize();
    if (size.isEmpty())
        return std::nullopt;
    const double aspect = double(size.width()) / size.height();
    if (std::abs(aspect - 1.0) <= squareAspectTolerance)
        return FrameShape::Square;
    return aspect > 1.0 ? FrameShape::Landscape : FrameShape::Portrait;
}

std::optional<double> PhotoMatcher::zoomRatio(const PhotoMetadata& first, const PhotoMetadata& second)
{
    const bool usesEquivalent = first.equivalentFocalLengthMillimeters && second.equivalentFocalLengthMillimeters;
    // Real focal lengths are only comparable on the same sensor.
    const bool isSameCamera = first.cameraMake == second.cameraMake && first.cameraModel == second.cameraModel;
    if (!usesEquivalent && !isSameCamera)
        return std::nullopt;
    return ratio(framingFocalLength(first, usesEquivalent), framingFocalLength(second, usesEquivalent));
}

std::optional<double> PhotoMatcher::framingFocalLength(const PhotoMetadata& metadata, bool usesEquivalent)
{
    const auto focalLength = usesEquivalent ? metadata.equivalentFocalLengthMillimeters : metadata.focalLengthMillimeters;
    if (!focalLength)
        return std::nullopt;
    return *focalLength * metadata.digitalZoomRatio.value_or(1.0);
}

std::optional<double> PhotoMatcher::ratio(const std::optional<double>& first, const std::optional<double>& second)
{
    if (!first || !second || *first <= 0.0 || *second <= 0.0)
        return std::nullopt;
    return std::max(*first, *second) / std::min(*first, *second);
}

bool PhotoMatcher::areKnownAndDifferent(const QString& first, const QString& second)
{
    return !first.isEmpty() && !second.isEmpty() && first != second;
}
