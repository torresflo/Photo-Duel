#include "metadata/TiffByteReader.h"

#include <QtEndian>

TiffByteReader::TiffByteReader(const QByteArray& data)
    : m_data(data)
{
    if (m_data.size() < 8)
        return;
    if (m_data.startsWith("II"))
        m_littleEndian = true;
    else if (m_data.startsWith("MM"))
        m_littleEndian = false;
    else
        return;
    m_valid = readUInt16(2) == 42;
}

bool TiffByteReader::isValid() const
{
    return m_valid;
}

quint32 TiffByteReader::firstDirectoryOffset() const
{
    return readUInt32(4);
}

bool TiffByteReader::contains(qint64 offset, qint64 length) const
{
    return offset >= 0 && length >= 0 && offset <= m_data.size() && length <= m_data.size() - offset;
}

quint16 TiffByteReader::readUInt16(qint64 offset) const
{
    if (!contains(offset, 2))
        return 0;
    const char* source = m_data.constData() + offset;
    return m_littleEndian ? qFromLittleEndian<quint16>(source) : qFromBigEndian<quint16>(source);
}

quint32 TiffByteReader::readUInt32(qint64 offset) const
{
    if (!contains(offset, 4))
        return 0;
    const char* source = m_data.constData() + offset;
    return m_littleEndian ? qFromLittleEndian<quint32>(source) : qFromBigEndian<quint32>(source);
}

qint32 TiffByteReader::readInt32(qint64 offset) const
{
    return static_cast<qint32>(readUInt32(offset));
}

QByteArray TiffByteReader::readBytes(qint64 offset, qint64 length) const
{
    if (!contains(offset, length))
        return {};
    return m_data.mid(offset, length);
}
