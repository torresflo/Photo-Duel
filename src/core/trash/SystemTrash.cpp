#include "trash/SystemTrash.h"

#include <QFile>

std::optional<QString> SystemTrash::moveToTrash(const QString& filePath)
{
    QFile file(filePath);
    if (file.moveToTrash())
        return std::nullopt;
    return describeFailure(filePath, file.errorString());
}
