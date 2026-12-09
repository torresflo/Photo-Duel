#pragma once

#include <QSqlDatabase>
#include <QString>

class FolderDatabase
{
public:
    static constexpr auto directoryName = ".photoduel";

    FolderDatabase(const QString& folderPath, const QString& fileName);
    ~FolderDatabase();

    FolderDatabase(const FolderDatabase&) = delete;
    FolderDatabase& operator=(const FolderDatabase&) = delete;

    static QString filePath(const QString& folderPath, const QString& fileName);

    bool isOpen() const;
    QSqlDatabase connection() const;

private:
    QString m_connectionName;
    bool m_open = false;
};
