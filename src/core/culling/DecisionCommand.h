#pragma once

#include "culling/Decision.h"

#include <QHash>
#include <QList>
#include <QUndoCommand>

class CullingSession;

class DecisionCommand : public QUndoCommand
{
public:
    DecisionCommand(CullingSession& session, const QHash<qsizetype, Decision>& decisions, const QString& text);

    void undo() override;
    void redo() override;

    bool changesAnything() const;
    QList<qsizetype> photoIndexes() const;

private:
    CullingSession& m_session;
    QHash<qsizetype, Decision> m_before;
    QHash<qsizetype, Decision> m_after;
};
