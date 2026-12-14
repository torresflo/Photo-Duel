#include "faces/FaceSettings.h"

#include <QSettings>

FaceSettings::FaceSettings(QSettings& settings)
    : m_settings(settings)
{
}

FaceParameters FaceSettings::load() const
{
    const FaceParameters defaults;
    FaceParameters parameters;
    m_settings.beginGroup(group);
    const auto value = [this](const char* key, const auto& fallback) { return m_settings.value(key, fallback); };
    parameters.analyzesFaces = value("analyzesFaces", defaults.analyzesFaces).toBool();
    parameters.judgesSharpnessOnFaces = value("judgesSharpnessOnFaces", defaults.judgesSharpnessOnFaces).toBool();
    parameters.flagsClosedEyes = value("flagsClosedEyes", defaults.flagsClosedEyes).toBool();
    parameters.closedEyesOpeningPercent = value("closedEyesOpeningPercent", defaults.closedEyesOpeningPercent).toInt();
    m_settings.endGroup();
    return parameters;
}

void FaceSettings::save(const FaceParameters& parameters)
{
    m_settings.beginGroup(group);
    m_settings.setValue("analyzesFaces", parameters.analyzesFaces);
    m_settings.setValue("judgesSharpnessOnFaces", parameters.judgesSharpnessOnFaces);
    m_settings.setValue("flagsClosedEyes", parameters.flagsClosedEyes);
    m_settings.setValue("closedEyesOpeningPercent", parameters.closedEyesOpeningPercent);
    m_settings.endGroup();
}
