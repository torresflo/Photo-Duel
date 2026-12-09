#pragma once

#include <QString>

#include <optional>

class RecycleBin
{
public:
    static bool isAvailable(const QString& folderPath);
    static std::optional<QString> moveToTrash(const QString& filePath);

private:
    static QString describeFailure(const QString& filePath, const QString& fallback);
};
