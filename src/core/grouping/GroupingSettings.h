#pragma once

#include "grouping/GroupingParameters.h"

class QSettings;

class GroupingSettings
{
public:
    explicit GroupingSettings(QSettings& settings);

    GroupingParameters load() const;
    void save(const GroupingParameters& parameters);

private:
    static constexpr auto group = "grouping";

    QSettings& m_settings;
};
