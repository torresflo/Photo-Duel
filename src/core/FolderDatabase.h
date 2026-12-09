#pragma once

#include <QSqlDatabase>
#include <QString>

class FolderDatabase
{
public:
    static constexpr auto fileName = ".photoduel.db";

    explicit FolderDatabase(const QString& folderPath);
    ~FolderDatabase();

    FolderDatabase(const FolderDatabase&) = delete;
    FolderDatabase& operator=(const FolderDatabase&) = delete;

    bool isOpen() const;
    QSqlDatabase connection() const;

private:
    QString m_connectionName;
    bool m_open = false;
};
