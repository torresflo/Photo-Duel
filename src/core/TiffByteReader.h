#pragma once

#include <QByteArray>

class TiffByteReader
{
public:
    explicit TiffByteReader(const QByteArray& data);

    bool isValid() const;
    quint32 firstDirectoryOffset() const;
    bool contains(qint64 offset, qint64 length) const;

    quint16 readUInt16(qint64 offset) const;
    quint32 readUInt32(qint64 offset) const;
    qint32 readInt32(qint64 offset) const;
    QByteArray readBytes(qint64 offset, qint64 length) const;

private:
    QByteArray m_data;
    bool m_littleEndian = true;
    bool m_valid = false;
};
