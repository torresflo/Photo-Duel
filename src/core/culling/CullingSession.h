#pragma once

#include "culling/Decision.h"
#include "grouping/PhotoGrouper.h"
#include "analysis/PhotoRecord.h"

#include <QHash>
#include <QObject>
#include <QStringList>

#include <memory>

class DecisionStore;

class CullingSession : public QObject
{
    Q_OBJECT

public:
    explicit CullingSession(QObject* parent = nullptr);
    ~CullingSession() override;

    void open(const QString& folderPath, const QList<PhotoRecord>& photos);
    Decision decision(qsizetype photoIndex) const;
    void setDecisions(const QHash<qsizetype, Decision>& decisions);

    qsizetype count(Decision decision) const;
    qsizetype count(const PhotoGroup& group, Decision decision) const;
    bool isDone(const PhotoGroup& group) const;

signals:
    void decisionsChanged(const QList<qsizetype>& photoIndexes);
    void saveFailed();

private:
    std::unique_ptr<DecisionStore> m_store;
    QStringList m_fileNames;
    QList<Decision> m_decisions;
};
