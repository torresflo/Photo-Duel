#pragma once

#include "grouping/GroupingParameters.h"
#include "analysis/PhotoRecord.h"

#include <optional>

class PhotoMatcher
{
public:
    explicit PhotoMatcher(const GroupingParameters& parameters);

    bool matches(const PhotoRecord& first, const PhotoRecord& second) const;

private:
    enum class FrameShape { Landscape, Portrait, Square };

    GroupingParameters m_parameters;

    bool haveSameFrameShape(const PhotoRecord& first, const PhotoRecord& second) const;
    bool haveSameCamera(const PhotoMetadata& first, const PhotoMetadata& second) const;
    bool haveSameLens(const PhotoMetadata& first, const PhotoMetadata& second) const;
    bool haveSimilarZoom(const PhotoMetadata& first, const PhotoMetadata& second) const;
    bool areClose(const PhotoMetadata& first, const PhotoMetadata& second) const;
    bool haveSimilarStructure(const PhotoRecord& first, const PhotoRecord& second) const;
    bool haveSimilarColors(const PhotoRecord& first, const PhotoRecord& second) const;

    std::optional<FrameShape> frameShape(const PhotoRecord& photo) const;
    static std::optional<double> zoomRatio(const PhotoMetadata& first, const PhotoMetadata& second);
    static std::optional<double> framingFocalLength(const PhotoMetadata& metadata, bool usesEquivalent);
    static std::optional<double> ratio(const std::optional<double>& first, const std::optional<double>& second);
    static bool areKnownAndDifferent(const QString& first, const QString& second);
};
