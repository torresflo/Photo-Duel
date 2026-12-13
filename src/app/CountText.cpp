#include "CountText.h"

QString CountText::format(qsizetype count, const QString& singular, const QString& plural)
{
    return QString("%1 %2").arg(count).arg(count == 1 ? singular : plural);
}
