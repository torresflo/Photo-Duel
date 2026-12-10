#pragma once

#include "storage/FolderDatabase.h"
#include "analysis/PhotoRecord.h"

#include <QHash>
#include <QString>

class QSqlQuery;

class AnalysisCache
{
public:
    static constexpr auto fileName = "cache.db";

    explicit AnalysisCache(const QString& folderPath);

    bool isOpen() const;
    QHash<QString, PhotoRecord> load(const QString& folderPath) const;
    void store(const QList<PhotoRecord>& photos);

private:
    static constexpr int schemaVersion = 3;

    FolderDatabase m_database;
    bool m_open = false;

    bool prepareSchema();
    PhotoRecord readRecord(const QSqlQuery& query, const QString& folderPath) const;
    void bindRecord(QSqlQuery& query, const PhotoRecord& photo) const;
};
