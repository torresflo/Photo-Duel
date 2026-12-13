#include "comparison/ChallengerCycle.h"

ChallengerCycle::ChallengerCycle(const QList<Decision>& decisions, qsizetype championPosition)
    : m_decisions(decisions)
    , m_championPosition(championPosition)
{
}

std::optional<qsizetype> ChallengerCycle::firstFrom(qsizetype position) const
{
    return search(position, 1);
}

std::optional<qsizetype> ChallengerCycle::next(qsizetype position) const
{
    return search(position + 1, 1);
}

std::optional<qsizetype> ChallengerCycle::previous(qsizetype position) const
{
    return search(position - 1, -1);
}

bool ChallengerCycle::isChallenger(qsizetype position) const
{
    return position != m_championPosition && m_decisions[position] != Decision::Reject;
}

std::optional<qsizetype> ChallengerCycle::search(qsizetype start, qsizetype step) const
{
    for (qsizetype offset = 0; offset < m_decisions.size(); ++offset) {
        const qsizetype position = wrapped(start + offset * step);
        if (isChallenger(position))
            return position;
    }
    return std::nullopt;
}

qsizetype ChallengerCycle::wrapped(qsizetype position) const
{
    const qsizetype count = m_decisions.size();
    return (position % count + count) % count;
}
