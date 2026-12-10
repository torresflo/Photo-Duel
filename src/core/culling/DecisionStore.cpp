#include "culling/DecisionStore.h"

#include <QSqlQuery>
#include <QVariant>

DecisionStore::DecisionStore(const QString& folderPath)
    : m_database(folderPath, fileName)
{
    m_open = m_database.isOpen() && prepareSchema();
}

bool DecisionStore::isOpen() const
{
    return m_open;
}

bool DecisionStore::prepareSchema()
{
    QSqlQuery query(m_database.connection());
    return query.exec("CREATE TABLE IF NOT EXISTS decisions (file_name TEXT PRIMARY KEY, decision INTEGER NOT NULL)");
}

QHash<QString, Decision> DecisionStore::load() const
{
    QHash<QString, Decision> decisions;
    if (!m_open)
        return decisions;
    QSqlQuery query(m_database.connection());
    query.setForwardOnly(true);
    if (!query.exec("SELECT file_name, decision FROM decisions"))
        return decisions;
    while (query.next()) {
        const int value = query.value(1).toInt();
        if (value == static_cast<int>(Decision::Keep) || value == static_cast<int>(Decision::Reject))
            decisions.insert(query.value(0).toString(), static_cast<Decision>(value));
    }
    return decisions;
}

bool DecisionStore::save(const QHash<QString, Decision>& decisionsByFileName)
{
    if (!m_open)
        return false;
    QSqlDatabase connection = m_database.connection();
    connection.transaction();
    QSqlQuery upsert(connection);
    upsert.prepare("INSERT OR REPLACE INTO decisions VALUES (:file_name, :decision)");
    QSqlQuery remove(connection);
    remove.prepare("DELETE FROM decisions WHERE file_name = :file_name");
    bool succeeded = true;
    for (auto entry = decisionsByFileName.cbegin(); entry != decisionsByFileName.cend(); ++entry) {
        QSqlQuery& query = entry.value() == Decision::Undecided ? remove : upsert;
        query.bindValue(":file_name", entry.key());
        if (entry.value() != Decision::Undecided)
            query.bindValue(":decision", static_cast<int>(entry.value()));
        succeeded = query.exec() && succeeded;
    }
    return connection.commit() && succeeded;
}
