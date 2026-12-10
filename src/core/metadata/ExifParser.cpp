#include "metadata/ExifParser.h"

#include <QTimeZone>

#include <cmath>

qint64 ExifParser::typeSize(quint16 type)
{
    switch (type) {
    case TypeByte: case TypeAscii: case TypeSignedByte: case TypeUndefined: return 1;
    case TypeShort: case TypeSignedShort: return 2;
    case TypeLong: case TypeSignedLong: case TypeFloat: return 4;
    case TypeRational: case TypeSignedRational: case TypeDouble: return 8;
    default: return 0;
    }
}

PhotoMetadata ExifParser::parse(const QByteArray& tiffData, qint64 tiffOffsetInFile) const
{
    PhotoMetadata metadata;
    const TiffByteReader reader(tiffData);
    if (!reader.isValid())
        return metadata;

    const TiffDirectory primary = readDirectory(reader, reader.firstDirectoryOffset());
    const TiffDirectory exif = readSubDirectory(reader, primary, TagExifPointer);
    const TiffDirectory gps = readSubDirectory(reader, primary, TagGpsPointer);
    const TiffDirectory thumbnail = readDirectory(reader, primary.nextDirectoryOffset);

    metadata.captureTime = readCaptureTime(reader, primary, exif);
    metadata.position = readPosition(reader, gps);
    metadata.cameraMake = readString(reader, primary, TagMake);
    metadata.cameraModel = readString(reader, primary, TagModel);
    metadata.orientation = static_cast<int>(readUnsigned(reader, primary, TagOrientation).value_or(1));
    if (metadata.orientation < 1 || metadata.orientation > 8)
        metadata.orientation = 1;

    const auto width = readUnsigned(reader, exif, TagPixelXDimension);
    const auto height = readUnsigned(reader, exif, TagPixelYDimension);
    if (width && height)
        metadata.pixelSize = QSize(static_cast<int>(*width), static_cast<int>(*height));

    metadata.exposureTimeSeconds = readRational(reader, exif, TagExposureTime);
    metadata.apertureFNumber = readRational(reader, exif, TagFNumber);
    if (const auto iso = readUnsigned(reader, exif, TagIsoSensitivity))
        metadata.isoSensitivity = static_cast<int>(*iso);
    metadata.focalLengthMillimeters = readRational(reader, exif, TagFocalLength);
    metadata.equivalentFocalLengthMillimeters = readEquivalentFocalLength(reader, exif);
    metadata.digitalZoomRatio = readDigitalZoomRatio(reader, exif);
    metadata.lensModel = readString(reader, exif, TagLensModel);
    metadata.embeddedThumbnail = readThumbnail(reader, thumbnail, tiffOffsetInFile);
    return metadata;
}

ExifParser::TiffDirectory ExifParser::readDirectory(const TiffByteReader& reader, quint32 offset) const
{
    TiffDirectory directory;
    if (offset == 0 || !reader.contains(offset, 2))
        return directory;

    const quint32 entryCount = reader.readUInt16(offset);
    const qint64 entriesStart = static_cast<qint64>(offset) + 2;
    if (entryCount > maximumDirectoryEntries || !reader.contains(entriesStart, entryCount * 12LL))
        return directory;

    for (quint32 index = 0; index < entryCount; ++index) {
        const qint64 entryOffset = entriesStart + index * 12LL;
        if (const auto entry = readEntry(reader, entryOffset))
            directory.entries.insert(reader.readUInt16(entryOffset), *entry);
    }
    directory.nextDirectoryOffset = reader.readUInt32(entriesStart + entryCount * 12LL);
    return directory;
}

ExifParser::TiffDirectory ExifParser::readSubDirectory(const TiffByteReader& reader, const TiffDirectory& parent,
                                                       quint16 pointerTag) const
{
    const auto offset = readUnsigned(reader, parent, pointerTag);
    return offset ? readDirectory(reader, *offset) : TiffDirectory{};
}

std::optional<ExifParser::TiffEntry> ExifParser::readEntry(const TiffByteReader& reader, qint64 entryOffset) const
{
    TiffEntry entry;
    entry.type = reader.readUInt16(entryOffset + 2);
    entry.count = reader.readUInt32(entryOffset + 4);
    const qint64 valueSize = typeSize(entry.type) * static_cast<qint64>(entry.count);
    if (valueSize == 0)
        return std::nullopt;

    const qint64 valueFieldOffset = entryOffset + 8;
    entry.valueOffset = valueSize <= 4 ? static_cast<quint32>(valueFieldOffset) : reader.readUInt32(valueFieldOffset);
    if (!reader.contains(entry.valueOffset, valueSize))
        return std::nullopt;
    return entry;
}

QString ExifParser::readString(const TiffByteReader& reader, const TiffDirectory& directory, quint16 tag) const
{
    const auto entry = directory.entries.constFind(tag);
    if (entry == directory.entries.cend() || (entry->type != TypeAscii && entry->type != TypeByte))
        return {};

    QByteArray bytes = reader.readBytes(entry->valueOffset, entry->count);
    const qsizetype terminator = bytes.indexOf('\0');
    if (terminator >= 0)
        bytes.truncate(terminator);
    return QString::fromUtf8(bytes).trimmed();
}

std::optional<quint32> ExifParser::readUnsigned(const TiffByteReader& reader, const TiffDirectory& directory,
                                                quint16 tag) const
{
    const auto entry = directory.entries.constFind(tag);
    if (entry == directory.entries.cend())
        return std::nullopt;
    if (entry->type == TypeShort)
        return reader.readUInt16(entry->valueOffset);
    if (entry->type == TypeLong)
        return reader.readUInt32(entry->valueOffset);
    return std::nullopt;
}

std::optional<double> ExifParser::readRational(const TiffByteReader& reader, const TiffDirectory& directory,
                                               quint16 tag, quint32 index) const
{
    const auto entry = directory.entries.constFind(tag);
    if (entry == directory.entries.cend() || index >= entry->count)
        return std::nullopt;

    const qint64 offset = entry->valueOffset + index * 8LL;
    double numerator = 0.0;
    double denominator = 0.0;
    if (entry->type == TypeRational) {
        numerator = reader.readUInt32(offset);
        denominator = reader.readUInt32(offset + 4);
    } else if (entry->type == TypeSignedRational) {
        numerator = reader.readInt32(offset);
        denominator = reader.readInt32(offset + 4);
    } else {
        return std::nullopt;
    }
    if (denominator == 0.0)
        return std::nullopt;
    return numerator / denominator;
}

std::optional<QDateTime> ExifParser::readCaptureTime(const TiffByteReader& reader, const TiffDirectory& primary,
                                                     const TiffDirectory& exif) const
{
    const auto original = buildDateTime(readString(reader, exif, TagDateTimeOriginal),
                                        readString(reader, exif, TagSubsecondTimeOriginal),
                                        readString(reader, exif, TagOffsetTimeOriginal));
    if (original)
        return original;
    return buildDateTime(readString(reader, primary, TagDateTime), readString(reader, exif, TagSubsecondTime),
                         readString(reader, exif, TagOffsetTime));
}

std::optional<QDateTime> ExifParser::buildDateTime(const QString& dateTimeText, const QString& subsecondsText,
                                                   const QString& offsetText) const
{
    if (dateTimeText.size() < 19)
        return std::nullopt;
    const QDate date = QDate::fromString(dateTimeText.left(10), u"yyyy:MM:dd");
    QTime time = QTime::fromString(dateTimeText.mid(11, 8), u"HH:mm:ss");
    if (!date.isValid() || !time.isValid())
        return std::nullopt;

    const QString milliseconds = subsecondsText.left(3).leftJustified(3, u'0');
    bool isNumber = false;
    const int millisecondValue = milliseconds.toInt(&isNumber);
    if (isNumber && !subsecondsText.isEmpty())
        time = time.addMSecs(millisecondValue);

    // Without an explicit offset the local wall-clock time is stored as UTC, which keeps
    // ordering and time gaps exact (no daylight-saving ambiguity).
    const auto offsetSeconds = parseUtcOffsetSeconds(offsetText);
    const QTimeZone zone = offsetSeconds ? QTimeZone::fromSecondsAheadOfUtc(*offsetSeconds) : QTimeZone::UTC;
    return QDateTime(date, time, zone);
}

std::optional<int> ExifParser::parseUtcOffsetSeconds(const QString& offsetText) const
{
    if (offsetText.size() != 6 || (offsetText[0] != u'+' && offsetText[0] != u'-') || offsetText[3] != u':')
        return std::nullopt;
    bool hoursValid = false;
    bool minutesValid = false;
    const int hours = offsetText.mid(1, 2).toInt(&hoursValid);
    const int minutes = offsetText.mid(4, 2).toInt(&minutesValid);
    if (!hoursValid || !minutesValid)
        return std::nullopt;
    const int sign = offsetText[0] == u'-' ? -1 : 1;
    return sign * (hours * 3600 + minutes * 60);
}

std::optional<double> ExifParser::readEquivalentFocalLength(const TiffByteReader& reader,
                                                          const TiffDirectory& exif) const
{
    const auto millimeters = readUnsigned(reader, exif, TagFocalLengthIn35mmFilm);
    if (!millimeters || *millimeters == 0)
        return std::nullopt;
    return *millimeters;
}

std::optional<double> ExifParser::readDigitalZoomRatio(const TiffByteReader& reader, const TiffDirectory& exif) const
{
    if (!exif.entries.contains(TagDigitalZoomRatio))
        return std::nullopt;
    // A zero numerator means that digital zoom was not used.
    const auto ratio = readRational(reader, exif, TagDigitalZoomRatio);
    return ratio && *ratio > 1.0 ? *ratio : 1.0;
}

std::optional<GeoPosition> ExifParser::readPosition(const TiffByteReader& reader, const TiffDirectory& gps) const
{
    const auto latitude = readCoordinate(reader, gps, TagGpsLatitude, TagGpsLatitudeReference, u'S');
    const auto longitude = readCoordinate(reader, gps, TagGpsLongitude, TagGpsLongitudeReference, u'W');
    if (!latitude || !longitude)
        return std::nullopt;
    const bool isNullIsland = *latitude == 0.0 && *longitude == 0.0;
    if (isNullIsland || std::abs(*latitude) > 90.0 || std::abs(*longitude) > 180.0)
        return std::nullopt;
    return GeoPosition{*latitude, *longitude};
}

std::optional<double> ExifParser::readCoordinate(const TiffByteReader& reader, const TiffDirectory& gps,
                                                 quint16 valueTag, quint16 referenceTag, QChar negativeReference) const
{
    const auto degrees = readRational(reader, gps, valueTag, 0);
    const auto minutes = readRational(reader, gps, valueTag, 1);
    const auto seconds = readRational(reader, gps, valueTag, 2);
    if (!degrees || !minutes || !seconds)
        return std::nullopt;
    const double value = *degrees + *minutes / 60.0 + *seconds / 3600.0;
    const QString reference = readString(reader, gps, referenceTag);
    return reference.startsWith(negativeReference, Qt::CaseInsensitive) ? -value : value;
}

std::optional<ByteRange> ExifParser::readThumbnail(const TiffByteReader& reader, const TiffDirectory& thumbnail,
                                                   qint64 tiffOffsetInFile) const
{
    const auto offset = readUnsigned(reader, thumbnail, TagThumbnailOffset);
    const auto length = readUnsigned(reader, thumbnail, TagThumbnailLength);
    if (!offset || !length || *length < 4 || !reader.contains(*offset, *length))
        return std::nullopt;
    if (reader.readBytes(*offset, 2) != QByteArray("\xFF\xD8", 2))
        return std::nullopt;
    return ByteRange{tiffOffsetInFile + *offset, *length};
}
