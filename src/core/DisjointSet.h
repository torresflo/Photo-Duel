#pragma once

#include <QList>

class DisjointSet
{
public:
    explicit DisjointSet(qsizetype size);

    qsizetype find(qsizetype element);
    void unite(qsizetype first, qsizetype second);

private:
    QList<qsizetype> m_parents;
};
