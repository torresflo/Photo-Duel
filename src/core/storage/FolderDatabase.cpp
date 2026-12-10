#include "storage/FolderDatabase.h"

#include <QDir>
#include <QUuid>

FolderDatabase::FolderDatabase(const QString& folderPath, const QString& fileName)
    : m_connectionName(QUuid::createUuid().toString())
{
    QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    database.setDatabaseName(filePath(folderPath, fileName));
    m_open = QDir(folderPath).mkpath(directoryName) && database.open();
}

FolderDatabase::~FolderDatabase()
{
    connection().close();
    QSqlDatabase::removeDatabase(m_connectionName);
}

QString FolderDatabase::filePath(const QString& folderPath, const QString& fileName)
{
    return QDir(folderPath).filePath(QString("%1/%2").arg(directoryName, fileName));
}

bool FolderDatabase::isOpen() const
{
    return m_open;
}

QSqlDatabase FolderDatabase::connection() const
{
    return QSqlDatabase::database(m_connectionName, false);
}
