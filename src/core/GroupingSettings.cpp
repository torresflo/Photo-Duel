#include "GroupingSettings.h"

#include <QSettings>

GroupingSettings::GroupingSettings(QSettings& settings)
    : m_settings(settings)
{
}

GroupingParameters GroupingSettings::load() const
{
    const GroupingParameters defaults;
    GroupingParameters parameters;
    m_settings.beginGroup(group);
    const auto value = [this](const char* key, const auto& fallback) { return m_settings.value(key, fallback); };
    parameters.maximumTimeGapMilliseconds = value("maximumTimeGapMilliseconds", defaults.maximumTimeGapMilliseconds).toLongLong();
    parameters.comparesWholeTimeWindow = value("comparesWholeTimeWindow", defaults.comparesWholeTimeWindow).toBool();
    parameters.splitsByDistance = value("splitsByDistance", defaults.splitsByDistance).toBool();
    parameters.maximumDistanceMeters = value("maximumDistanceMeters", defaults.maximumDistanceMeters).toDouble();
    parameters.splitsByZoom = value("splitsByZoom", defaults.splitsByZoom).toBool();
    parameters.maximumZoomRatio = value("maximumZoomRatio", defaults.maximumZoomRatio).toDouble();
    const QVariant legacyOrientation = value("splitsOrientations", defaults.splitsByOrientation);
    const QVariant legacyCameraAndLens = value("splitsCamerasAndLenses", defaults.splitsByCamera);
    parameters.splitsByOrientation = value("splitsByOrientation", legacyOrientation).toBool();
    parameters.squareTolerancePercent = value("squareTolerancePercent", defaults.squareTolerancePercent).toInt();
    parameters.splitsByCamera = value("splitsByCamera", legacyCameraAndLens).toBool();
    parameters.splitsByLens = value("splitsByLens", legacyCameraAndLens).toBool();
    parameters.splitsByHashDistance = value("splitsByHashDistance", defaults.splitsByHashDistance).toBool();
    parameters.maximumHashDistance = value("maximumHashDistance", defaults.maximumHashDistance).toInt();
    parameters.splitsByColorDifference = value("splitsByColorDifference", defaults.splitsByColorDifference).toBool();
    parameters.maximumColorDifferencePercent =
        value("maximumColorDifferencePercent", defaults.maximumColorDifferencePercent).toInt();
    parameters.groupsExactDuplicates = value("groupsExactDuplicates", defaults.groupsExactDuplicates).toBool();
    m_settings.endGroup();
    return parameters;
}

void GroupingSettings::save(const GroupingParameters& parameters)
{
    m_settings.beginGroup(group);
    m_settings.setValue("maximumTimeGapMilliseconds", parameters.maximumTimeGapMilliseconds);
    m_settings.setValue("comparesWholeTimeWindow", parameters.comparesWholeTimeWindow);
    m_settings.setValue("splitsByDistance", parameters.splitsByDistance);
    m_settings.setValue("maximumDistanceMeters", parameters.maximumDistanceMeters);
    m_settings.setValue("splitsByZoom", parameters.splitsByZoom);
    m_settings.setValue("maximumZoomRatio", parameters.maximumZoomRatio);
    m_settings.setValue("splitsByOrientation", parameters.splitsByOrientation);
    m_settings.setValue("squareTolerancePercent", parameters.squareTolerancePercent);
    m_settings.setValue("splitsByCamera", parameters.splitsByCamera);
    m_settings.setValue("splitsByLens", parameters.splitsByLens);
    m_settings.setValue("splitsByHashDistance", parameters.splitsByHashDistance);
    m_settings.setValue("maximumHashDistance", parameters.maximumHashDistance);
    m_settings.setValue("splitsByColorDifference", parameters.splitsByColorDifference);
    m_settings.setValue("maximumColorDifferencePercent", parameters.maximumColorDifferencePercent);
    m_settings.setValue("groupsExactDuplicates", parameters.groupsExactDuplicates);
    // Keys of the previous version, read by load() only until the first save.
    m_settings.remove("splitsOrientations");
    m_settings.remove("splitsCamerasAndLenses");
    m_settings.endGroup();
}
