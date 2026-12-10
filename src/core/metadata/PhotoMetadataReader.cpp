#include "metadata/PhotoMetadataReader.h"

#include "metadata/ExifParser.h"
#include "metadata/JpegHeaderReader.h"

#include <QFile>
#include <QImageReader>

PhotoMetadata PhotoMetadataReader::read(const QString& filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    if (auto metadata = readJpeg(file))
        return *metadata;
    file.close();
    return readWithImageReader(filePath);
}

std::optional<PhotoMetadata> PhotoMetadataReader::readJpeg(QFile& file) const
{
    const auto header = JpegHeaderReader().read(file);
    if (!header)
        return std::nullopt;

    PhotoMetadata metadata = ExifParser().parse(header->exifTiffData, header->exifTiffOffset);
    if (header->pixelSize.isValid())
        metadata.pixelSize = header->pixelSize;
    return metadata;
}

PhotoMetadata PhotoMetadataReader::readWithImageReader(const QString& filePath) const
{
    PhotoMetadata metadata;
    metadata.pixelSize = QImageReader(filePath).size();
    return metadata;
}
