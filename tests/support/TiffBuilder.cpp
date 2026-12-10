#include "support/TiffBuilder.h"

#include <QtEndian>

TiffBuilder::TiffBuilder(bool littleEndian)
    : m_littleEndian(littleEndian)
{
}

void TiffBuilder::addAscii(Directory directory, quint16 tag, const QString& text)
{
    QByteArray value = text.toUtf8();
    value.append('\0');
    m_directories[directory].insert(tag, Entry{2, static_cast<quint32>(value.size()), value});
}

void TiffBuilder::addShort(Directory directory, quint16 tag, quint16 value)
{
    m_directories[directory].insert(tag, Entry{3, 1, encodeUInt16(value)});
}

void TiffBuilder::addLong(Directory directory, quint16 tag, quint32 value)
{
    m_directories[directory].insert(tag, Entry{4, 1, encodeUInt32(value)});
}

void TiffBuilder::addRationals(Directory directory, quint16 tag, const QList<QPair<quint32, quint32>>& values)
{
    QByteArray value;
    for (const auto& [numerator, denominator] : values)
        value += encodeUInt32(numerator) + encodeUInt32(denominator);
    m_directories[directory].insert(tag, Entry{5, static_cast<quint32>(values.size()), value});
}

void TiffBuilder::setThumbnail(const QByteArray& jpegBytes)
{
    m_thumbnail = jpegBytes;
}

QByteArray TiffBuilder::build() const
{
    QMap<Directory, EntryMap> directories = directoriesWithPointers();

    QMap<Directory, qint64> directoryOffsets;
    qint64 offset = 8;
    for (auto directory = directories.cbegin(); directory != directories.cend(); ++directory) {
        directoryOffsets[directory.key()] = offset;
        offset += 2 + 12 * directory->size() + 4;
    }
    for (EntryMap& entries : directories) {
        for (Entry& entry : entries) {
            if (entry.value.size() <= 4)
                continue;
            entry.dataOffset = offset;
            offset += entry.value.size() + entry.value.size() % 2;
        }
    }
    const qint64 thumbnailOffset = offset;

    if (directories.contains(Directory::Exif))
        directories[Directory::Primary][0x8769].value = encodeUInt32(directoryOffsets[Directory::Exif]);
    if (directories.contains(Directory::Gps))
        directories[Directory::Primary][0x8825].value = encodeUInt32(directoryOffsets[Directory::Gps]);
    if (directories.contains(Directory::Thumbnail))
        directories[Directory::Thumbnail][0x0201].value = encodeUInt32(thumbnailOffset);

    QByteArray output(thumbnailOffset + m_thumbnail.size(), '\0');
    writeAt(output, 0, m_littleEndian ? QByteArray("II") : QByteArray("MM"));
    writeAt(output, 2, encodeUInt16(42));
    writeAt(output, 4, encodeUInt32(8));
    for (auto directory = directories.cbegin(); directory != directories.cend(); ++directory) {
        const bool isPrimary = directory.key() == Directory::Primary;
        const quint32 nextOffset = isPrimary ? directoryOffsets.value(Directory::Thumbnail, 0) : 0;
        writeDirectory(output, directoryOffsets[directory.key()], *directory, nextOffset);
    }
    writeAt(output, thumbnailOffset, m_thumbnail);
    return output;
}

QByteArray TiffBuilder::wrapInJpeg(const QByteArray& tiffData, const QByteArray& jpegBytes)
{
    const QByteArray payload = QByteArray("Exif\0\0", 6) + tiffData;
    QByteArray segmentLength(2, '\0');
    qToBigEndian<quint16>(static_cast<quint16>(payload.size() + 2), segmentLength.data());
    return QByteArray("\xFF\xD8\xFF\xE1", 4) + segmentLength + payload + jpegBytes.mid(2);
}

QByteArray TiffBuilder::encodeUInt16(quint16 value) const
{
    QByteArray bytes(2, '\0');
    m_littleEndian ? qToLittleEndian(value, bytes.data()) : qToBigEndian(value, bytes.data());
    return bytes;
}

QByteArray TiffBuilder::encodeUInt32(quint32 value) const
{
    QByteArray bytes(4, '\0');
    m_littleEndian ? qToLittleEndian(value, bytes.data()) : qToBigEndian(value, bytes.data());
    return bytes;
}

QMap<TiffBuilder::Directory, TiffBuilder::EntryMap> TiffBuilder::directoriesWithPointers() const
{
    QMap<Directory, EntryMap> directories = m_directories;
    directories[Directory::Primary];
    const QByteArray placeholder = encodeUInt32(0);
    if (directories.contains(Directory::Exif))
        directories[Directory::Primary].insert(0x8769, Entry{4, 1, placeholder});
    if (directories.contains(Directory::Gps))
        directories[Directory::Primary].insert(0x8825, Entry{4, 1, placeholder});
    if (!m_thumbnail.isEmpty()) {
        directories[Directory::Thumbnail].insert(0x0201, Entry{4, 1, placeholder});
        directories[Directory::Thumbnail].insert(0x0202, Entry{4, 1, encodeUInt32(m_thumbnail.size())});
    }
    return directories;
}

void TiffBuilder::writeDirectory(QByteArray& output, qint64 offset, const EntryMap& entries, quint32 nextOffset) const
{
    writeAt(output, offset, encodeUInt16(static_cast<quint16>(entries.size())));
    qint64 entryOffset = offset + 2;
    for (auto entry = entries.cbegin(); entry != entries.cend(); ++entry) {
        writeAt(output, entryOffset, encodeUInt16(entry.key()));
        writeAt(output, entryOffset + 2, encodeUInt16(entry->type));
        writeAt(output, entryOffset + 4, encodeUInt32(entry->count));
        if (entry->value.size() <= 4) {
            writeAt(output, entryOffset + 8, entry->value);
        } else {
            writeAt(output, entryOffset + 8, encodeUInt32(entry->dataOffset));
            writeAt(output, entry->dataOffset, entry->value);
        }
        entryOffset += 12;
    }
    writeAt(output, entryOffset, encodeUInt32(nextOffset));
}

void TiffBuilder::writeAt(QByteArray& output, qint64 offset, const QByteArray& bytes) const
{
    output.replace(offset, bytes.size(), bytes);
}
