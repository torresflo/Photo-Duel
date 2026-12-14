#include "AppSettings.h"

#include "faces/FaceSettings.h"
#include "grouping/GroupingSettings.h"

#include <QSettings>

QString AppSettings::lastFolder()
{
    return QSettings().value(lastFolderKey).toString();
}

void AppSettings::setLastFolder(const QString& folderPath)
{
    QSettings().setValue(lastFolderKey, folderPath);
}

QByteArray AppSettings::windowGeometry()
{
    return QSettings().value(windowGeometryKey).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray& geometry)
{
    QSettings().setValue(windowGeometryKey, geometry);
}

QByteArray AppSettings::splitterState()
{
    return QSettings().value(splitterStateKey).toByteArray();
}

void AppSettings::setSplitterState(const QByteArray& state)
{
    QSettings().setValue(splitterStateKey, state);
}

bool AppSettings::showsShortcutHints()
{
    return QSettings().value(shortcutHintsKey, true).toBool();
}

void AppSettings::setShowsShortcutHints(bool shows)
{
    QSettings().setValue(shortcutHintsKey, shows);
}

Theme::Mode AppSettings::themeMode()
{
    return Theme::modeFromName(QSettings().value(themeKey).toString());
}

void AppSettings::setThemeMode(Theme::Mode mode)
{
    QSettings().setValue(themeKey, Theme::modeName(mode));
}

GroupingParameters AppSettings::groupingParameters()
{
    QSettings settings;
    return GroupingSettings(settings).load();
}

void AppSettings::setGroupingParameters(const GroupingParameters& parameters)
{
    QSettings settings;
    GroupingSettings(settings).save(parameters);
}

FaceParameters AppSettings::faceParameters()
{
    QSettings settings;
    return FaceSettings(settings).load();
}

void AppSettings::setFaceParameters(const FaceParameters& parameters)
{
    QSettings settings;
    FaceSettings(settings).save(parameters);
}
