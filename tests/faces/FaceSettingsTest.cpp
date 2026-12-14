#include "faces/FaceSettings.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

class FaceSettingsTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;

    QString settingsPath() const
    {
        return m_directory.filePath("settings.ini");
    }

    FaceParameters everyValueChanged() const
    {
        FaceParameters parameters;
        parameters.analyzesFaces = false;
        parameters.judgesSharpnessOnFaces = false;
        parameters.flagsClosedEyes = false;
        parameters.closedEyesOpeningPercent = 45;
        return parameters;
    }

private slots:
    void init()
    {
        QFile::remove(settingsPath());
    }

    void loadsDefaultsWhenEmpty()
    {
        QSettings settings(settingsPath(), QSettings::IniFormat);
        QVERIFY(FaceSettings(settings).load() == FaceParameters{});
    }

    void roundTripsEveryValue()
    {
        {
            QSettings settings(settingsPath(), QSettings::IniFormat);
            FaceSettings(settings).save(everyValueChanged());
        }
        QSettings settings(settingsPath(), QSettings::IniFormat);
        QVERIFY(FaceSettings(settings).load() == everyValueChanged());
    }
};

QTEST_GUILESS_MAIN(FaceSettingsTest)
#include "FaceSettingsTest.moc"
