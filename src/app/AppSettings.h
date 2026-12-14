#pragma once

#include "faces/FaceParameters.h"
#include "grouping/GroupingParameters.h"
#include "theme/Theme.h"

#include <QByteArray>
#include <QString>

class AppSettings
{
public:
    static QString lastFolder();
    static void setLastFolder(const QString& folderPath);
    static QByteArray windowGeometry();
    static void setWindowGeometry(const QByteArray& geometry);
    static QByteArray splitterState();
    static void setSplitterState(const QByteArray& state);
    static bool showsShortcutHints();
    static void setShowsShortcutHints(bool shows);
    static Theme::Mode themeMode();
    static void setThemeMode(Theme::Mode mode);
    static GroupingParameters groupingParameters();
    static void setGroupingParameters(const GroupingParameters& parameters);
    static FaceParameters faceParameters();
    static void setFaceParameters(const FaceParameters& parameters);

private:
    static constexpr auto lastFolderKey = "lastFolder";
    static constexpr auto windowGeometryKey = "window/geometry";
    static constexpr auto splitterStateKey = "window/splitter";
    static constexpr auto shortcutHintsKey = "view/shortcutHints";
    static constexpr auto themeKey = "appearance/theme";
};
