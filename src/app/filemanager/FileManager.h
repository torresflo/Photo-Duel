#pragma once

#include <QString>

class FileManager
{
public:
    static QString name();
    static bool showFile(const QString& filePath);
};
