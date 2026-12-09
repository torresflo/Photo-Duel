#pragma once

#include "PhotoRecord.h"

#include <QHash>
#include <QSqlDatabase>
#include <QString>

class QSqlQuery;

class AnalysisCache
{
public:
    static constexpr auto fileName = ".photoduel.db";

    explicit AnalysisCache(const QString& folderPath);
    ~AnalysisCache();

    AnalysisCache(const AnalysisCache&) = delete;
    AnalysisCache& operator=(const AnalysisCache&) = delete;

    bool isOpen() const;
    QHash<QString, PhotoRecord> load(const QString& folderPath) const;
    void store(const QList<PhotoRecord>& photos);

private:
    static constexpr int schemaVersion = 1;

    QString m_connectionName;
    bool m_open = false;

    QSqlDatabase database() const;
    bool prepareSchema();
    PhotoRecord readRecord(const QSqlQuery& query, const QString& folderPath) const;
    void bindRecord(QSqlQuery& query, const PhotoRecord& photo) const;
};
