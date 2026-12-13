#pragma once

#include <QString>

class CountText
{
public:
    static QString format(qsizetype count, const QString& singular, const QString& plural);
};
