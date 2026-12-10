#pragma once

#include "metadata/PhotoMetadata.h"

#include <QString>

class QFile;

class PhotoMetadataReader
{
public:
    PhotoMetadata read(const QString& filePath) const;

private:
    std::optional<PhotoMetadata> readJpeg(QFile& file) const;
    PhotoMetadata readWithImageReader(const QString& filePath) const;
};
