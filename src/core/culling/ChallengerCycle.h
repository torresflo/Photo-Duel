#pragma once

#include "culling/Decision.h"

#include <QList>

#include <optional>

class ChallengerCycle
{
public:
    ChallengerCycle(const QList<Decision>& decisions, qsizetype championPosition);

    std::optional<qsizetype> firstFrom(qsizetype position) const;
    std::optional<qsizetype> next(qsizetype position) const;
    std::optional<qsizetype> previous(qsizetype position) const;

private:
    QList<Decision> m_decisions;
    qsizetype m_championPosition = 0;

    bool isChallenger(qsizetype position) const;
    std::optional<qsizetype> search(qsizetype start, qsizetype step) const;
    qsizetype wrapped(qsizetype position) const;
};
