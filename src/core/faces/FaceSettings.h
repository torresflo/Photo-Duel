#pragma once

#include "faces/FaceParameters.h"

class QSettings;

class FaceSettings
{
public:
    explicit FaceSettings(QSettings& settings);

    FaceParameters load() const;
    void save(const FaceParameters& parameters);

private:
    static constexpr auto group = "faces";

    QSettings& m_settings;
};
