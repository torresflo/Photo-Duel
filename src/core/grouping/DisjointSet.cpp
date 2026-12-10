#include "grouping/DisjointSet.h"

#include <numeric>

DisjointSet::DisjointSet(qsizetype size)
    : m_parents(size)
{
    std::iota(m_parents.begin(), m_parents.end(), 0);
}

qsizetype DisjointSet::find(qsizetype element)
{
    while (m_parents[element] != element) {
        m_parents[element] = m_parents[m_parents[element]];
        element = m_parents[element];
    }
    return element;
}

void DisjointSet::unite(qsizetype first, qsizetype second)
{
    const qsizetype firstRoot = find(first);
    const qsizetype secondRoot = find(second);
    if (firstRoot != secondRoot)
        m_parents[std::max(firstRoot, secondRoot)] = std::min(firstRoot, secondRoot);
}
