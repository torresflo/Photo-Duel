#pragma once

#include "metadata/PhotoMetadata.h"
#include "metadata/TiffByteReader.h"

#include <QHash>

class ExifParser
{
public:
    PhotoMetadata parse(const QByteArray& tiffData, qint64 tiffOffsetInFile) const;

private:
    enum Tag : quint16 {
        TagMake = 0x010F,
        TagModel = 0x0110,
        TagOrientation = 0x0112,
        TagDateTime = 0x0132,
        TagThumbnailOffset = 0x0201,
        TagThumbnailLength = 0x0202,
        TagExposureTime = 0x829A,
        TagFNumber = 0x829D,
        TagExifPointer = 0x8769,
        TagGpsPointer = 0x8825,
        TagIsoSensitivity = 0x8827,
        TagDateTimeOriginal = 0x9003,
        TagOffsetTime = 0x9010,
        TagOffsetTimeOriginal = 0x9011,
        TagFocalLength = 0x920A,
        TagSubsecondTime = 0x9290,
        TagSubsecondTimeOriginal = 0x9291,
        TagPixelXDimension = 0xA002,
        TagPixelYDimension = 0xA003,
        TagDigitalZoomRatio = 0xA404,
        TagFocalLengthIn35mmFilm = 0xA405,
        TagLensModel = 0xA434,
        TagGpsLatitudeReference = 0x0001,
        TagGpsLatitude = 0x0002,
        TagGpsLongitudeReference = 0x0003,
        TagGpsLongitude = 0x0004,
    };

    enum Type : quint16 {
        TypeByte = 1,
        TypeAscii = 2,
        TypeShort = 3,
        TypeLong = 4,
        TypeRational = 5,
        TypeSignedByte = 6,
        TypeUndefined = 7,
        TypeSignedShort = 8,
        TypeSignedLong = 9,
        TypeSignedRational = 10,
        TypeFloat = 11,
        TypeDouble = 12,
    };

    static constexpr quint32 maximumDirectoryEntries = 1000;

    struct TiffEntry
    {
        quint16 type = 0;
        quint32 count = 0;
        quint32 valueOffset = 0;
    };

    struct TiffDirectory
    {
        QHash<quint16, TiffEntry> entries;
        quint32 nextDirectoryOffset = 0;
    };

    static qint64 typeSize(quint16 type);

    TiffDirectory readDirectory(const TiffByteReader& reader, quint32 offset) const;
    TiffDirectory readSubDirectory(const TiffByteReader& reader, const TiffDirectory& parent, quint16 pointerTag) const;
    std::optional<TiffEntry> readEntry(const TiffByteReader& reader, qint64 entryOffset) const;

    QString readString(const TiffByteReader& reader, const TiffDirectory& directory, quint16 tag) const;
    std::optional<quint32> readUnsigned(const TiffByteReader& reader, const TiffDirectory& directory, quint16 tag) const;
    std::optional<double> readRational(const TiffByteReader& reader, const TiffDirectory& directory, quint16 tag,
                                       quint32 index = 0) const;

    std::optional<QDateTime> readCaptureTime(const TiffByteReader& reader, const TiffDirectory& primary,
                                             const TiffDirectory& exif) const;
    std::optional<QDateTime> buildDateTime(const QString& dateTimeText, const QString& subsecondsText,
                                           const QString& offsetText) const;
    std::optional<int> parseUtcOffsetSeconds(const QString& offsetText) const;
    std::optional<double> readEquivalentFocalLength(const TiffByteReader& reader, const TiffDirectory& exif) const;
    std::optional<double> readDigitalZoomRatio(const TiffByteReader& reader, const TiffDirectory& exif) const;
    std::optional<GeoPosition> readPosition(const TiffByteReader& reader, const TiffDirectory& gps) const;
    std::optional<double> readCoordinate(const TiffByteReader& reader, const TiffDirectory& gps, quint16 valueTag,
                                         quint16 referenceTag, QChar negativeReference) const;
    std::optional<ByteRange> readThumbnail(const TiffByteReader& reader, const TiffDirectory& thumbnail,
                                           qint64 tiffOffsetInFile) const;
};
