#include "filemanager/FileManager.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

QString FileManager::name()
{
    return "File Manager";
}

bool FileManager::showFile(const QString& filePath)
{
    // Most file managers implement the freedesktop.org FileManager1 service, which selects the file;
    // the others still get the folder opened.
    QDBusMessage message = QDBusMessage::createMethodCall("org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
                                                          "org.freedesktop.FileManager1", "ShowItems");
    message << QStringList{QUrl::fromLocalFile(filePath).toString()} << QString();
    if (QDBusConnection::sessionBus().call(message).type() == QDBusMessage::ReplyMessage)
        return true;
    return QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(filePath).absolutePath()));
}
