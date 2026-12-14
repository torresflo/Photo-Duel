#include "filemanager/FileManager.h"

#include <QDir>
#include <QProcess>

QString FileManager::name()
{
    return "Explorer";
}

bool FileManager::showFile(const QString& filePath)
{
    // Explorer reads "/select," and the path as one argument: quoting it by hand keeps commas in the path.
    QProcess explorer;
    explorer.setProgram("explorer.exe");
    explorer.setNativeArguments(QString("/select,\"%1\"").arg(QDir::toNativeSeparators(filePath)));
    return explorer.startDetached();
}
