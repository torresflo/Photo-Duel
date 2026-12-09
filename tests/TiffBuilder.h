#pragma once

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>

class TiffBuilder
{
public:
    enum class Directory { Primary, Exif, Gps, Thumbnail };

    explicit TiffBuilder(bool littleEndian = true);

    void addAscii(Directory directory, quint16 tag, const QString& text);
    void addShort(Directory directory, quint16 tag, quint16 value);
    void addLong(Directory directory, quint16 tag, quint32 value);
    void addRationals(Directory directory, quint16 tag, const QList<QPair<quint32, quint32>>& values);
    void setThumbnail(const QByteArray& jpegBytes);

    QByteArray build() const;

    static QByteArray wrapInJpeg(const QByteArray& tiffData, const QByteArray& jpegBytes);

private:
    struct Entry
    {
        quint16 type = 0;
        quint32 count = 0;
        QByteArray value;
        qint64 dataOffset = 0;
    };

    using EntryMap = QMap<quint16, Entry>;

    bool m_littleEndian = true;
    QMap<Directory, EntryMap> m_directories;
    QByteArray m_thumbnail;

    QByteArray encodeUInt16(quint16 value) const;
    QByteArray encodeUInt32(quint32 value) const;
    QMap<Directory, EntryMap> directoriesWithPointers() const;
    void writeDirectory(QByteArray& output, qint64 offset, const EntryMap& entries, quint32 nextOffset) const;
    void writeAt(QByteArray& output, qint64 offset, const QByteArray& bytes) const;
};
