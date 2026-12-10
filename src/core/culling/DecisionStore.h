#pragma once

#include "culling/Decision.h"
#include "storage/FolderDatabase.h"

#include <QHash>
#include <QString>

class DecisionStore
{
public:
    static constexpr auto fileName = "decisions.db";

    explicit DecisionStore(const QString& folderPath);

    bool isOpen() const;
    QHash<QString, Decision> load() const;
    bool save(const QHash<QString, Decision>& decisionsByFileName);

private:
    FolderDatabase m_database;
    bool m_open = false;

    bool prepareSchema();
};
