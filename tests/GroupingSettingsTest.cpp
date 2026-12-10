#include "GroupingSettings.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

class GroupingSettingsTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;

    QString settingsPath() const
    {
        return m_directory.filePath("settings.ini");
    }

    GroupingParameters everyValueChanged() const
    {
        GroupingParameters parameters;
        parameters.maximumTimeGapMilliseconds = 25000;
        parameters.comparesWholeTimeWindow = false;
        parameters.splitsByDistance = false;
        parameters.maximumDistanceMeters = 120.0;
        parameters.splitsByZoom = false;
        parameters.maximumZoomRatio = 2.4;
        parameters.splitsByOrientation = false;
        parameters.squareTolerancePercent = 12;
        parameters.splitsByCamera = false;
        parameters.splitsByLens = false;
        parameters.splitsByHashDistance = false;
        parameters.maximumHashDistance = 18;
        parameters.splitsByColorDifference = false;
        parameters.maximumColorDifferencePercent = 65;
        parameters.groupsExactDuplicates = false;
        return parameters;
    }

    void compare(const GroupingParameters& actual, const GroupingParameters& expected) const
    {
        QCOMPARE(actual.maximumTimeGapMilliseconds, expected.maximumTimeGapMilliseconds);
        QCOMPARE(actual.comparesWholeTimeWindow, expected.comparesWholeTimeWindow);
        QCOMPARE(actual.splitsByDistance, expected.splitsByDistance);
        QCOMPARE(actual.maximumDistanceMeters, expected.maximumDistanceMeters);
        QCOMPARE(actual.splitsByZoom, expected.splitsByZoom);
        QCOMPARE(actual.maximumZoomRatio, expected.maximumZoomRatio);
        QCOMPARE(actual.splitsByOrientation, expected.splitsByOrientation);
        QCOMPARE(actual.squareTolerancePercent, expected.squareTolerancePercent);
        QCOMPARE(actual.splitsByCamera, expected.splitsByCamera);
        QCOMPARE(actual.splitsByLens, expected.splitsByLens);
        QCOMPARE(actual.splitsByHashDistance, expected.splitsByHashDistance);
        QCOMPARE(actual.maximumHashDistance, expected.maximumHashDistance);
        QCOMPARE(actual.splitsByColorDifference, expected.splitsByColorDifference);
        QCOMPARE(actual.maximumColorDifferencePercent, expected.maximumColorDifferencePercent);
        QCOMPARE(actual.groupsExactDuplicates, expected.groupsExactDuplicates);
    }

private slots:
    void init()
    {
        QFile::remove(settingsPath());
    }

    void loadsDefaultsWhenEmpty()
    {
        QSettings settings(settingsPath(), QSettings::IniFormat);
        compare(GroupingSettings(settings).load(), GroupingParameters{});
    }

    void roundTripsEveryValue()
    {
        {
            QSettings settings(settingsPath(), QSettings::IniFormat);
            GroupingSettings(settings).save(everyValueChanged());
        }
        QSettings settings(settingsPath(), QSettings::IniFormat);
        compare(GroupingSettings(settings).load(), everyValueChanged());
    }

    void readsPreviousSwitchesUntilSaved()
    {
        QSettings settings(settingsPath(), QSettings::IniFormat);
        settings.setValue("grouping/splitsOrientations", false);
        settings.setValue("grouping/splitsCamerasAndLenses", false);

        const GroupingParameters loaded = GroupingSettings(settings).load();
        QVERIFY(!loaded.splitsByOrientation);
        QVERIFY(!loaded.splitsByCamera);
        QVERIFY(!loaded.splitsByLens);

        GroupingSettings(settings).save(GroupingParameters{});
        QVERIFY(!settings.contains("grouping/splitsOrientations"));
        QVERIFY(!settings.contains("grouping/splitsCamerasAndLenses"));
    }
};

QTEST_GUILESS_MAIN(GroupingSettingsTest)
#include "GroupingSettingsTest.moc"
