#include "FolderDatabase.h"

#include <QDir>
#include <QUuid>

FolderDatabase::FolderDatabase(const QString& folderPath)
    : m_connectionName(QUuid::createUuid().toString())
{
    QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    database.setDatabaseName(QDir(folderPath).filePath(fileName));
    m_open = database.open();
}

FolderDatabase::~FolderDatabase()
{
    connection().close();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool FolderDatabase::isOpen() const
{
    return m_open;
}

QSqlDatabase FolderDatabase::connection() const
{
    return QSqlDatabase::database(m_connectionName, false);
}
