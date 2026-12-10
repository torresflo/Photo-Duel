#include "culling/DecisionCommand.h"

#include "culling/CullingSession.h"

#include <algorithm>

DecisionCommand::DecisionCommand(CullingSession& session, const QHash<qsizetype, Decision>& decisions,
                                 const QString& text)
    : QUndoCommand(text)
    , m_session(session)
{
    for (auto entry = decisions.cbegin(); entry != decisions.cend(); ++entry) {
        const Decision current = session.decision(entry.key());
        if (current == entry.value())
            continue;
        m_before.insert(entry.key(), current);
        m_after.insert(entry.key(), entry.value());
    }
}

void DecisionCommand::undo()
{
    m_session.setDecisions(m_before);
}

void DecisionCommand::redo()
{
    m_session.setDecisions(m_after);
}

bool DecisionCommand::changesAnything() const
{
    return !m_after.isEmpty();
}

QList<qsizetype> DecisionCommand::photoIndexes() const
{
    QList<qsizetype> indexes = m_after.keys();
    std::sort(indexes.begin(), indexes.end());
    return indexes;
}
