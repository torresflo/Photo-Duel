#include "metadata/JpegHeaderReader.h"

#include <QtEndian>

std::optional<JpegHeader> JpegHeaderReader::read(QIODevice& device) const
{
    if (device.read(2) != QByteArray("\xFF\xD8", 2))
        return std::nullopt;

    JpegHeader header;
    while (!header.pixelSize.isValid()) {
        const auto segment = readNextSegment(device);
        if (!segment)
            break;
        if (segment->marker == markerApplication1 && header.exifTiffData.isEmpty())
            readExif(device, *segment, header);
        else if (isStartOfFrameMarker(segment->marker))
            readFrameSize(device, *segment, header);
        if (!device.seek(segment->payloadOffset + segment->payloadLength))
            break;
    }
    return header;
}

std::optional<JpegHeaderReader::Segment> JpegHeaderReader::readNextSegment(QIODevice& device) const
{
    std::optional<quint8> marker = readMarker(device);
    while (marker && isStandaloneMarker(*marker))
        marker = readMarker(device);
    if (!marker || *marker == markerStartOfScan || *marker == markerEndOfImage)
        return std::nullopt;

    const QByteArray lengthBytes = device.read(2);
    if (lengthBytes.size() != 2)
        return std::nullopt;
    const quint16 length = qFromBigEndian<quint16>(lengthBytes.constData());
    if (length < 2)
        return std::nullopt;
    return Segment{*marker, device.pos(), length - 2};
}

std::optional<quint8> JpegHeaderReader::readMarker(QIODevice& device) const
{
    char byte = 0;
    if (!device.getChar(&byte) || static_cast<quint8>(byte) != 0xFF)
        return std::nullopt;
    while (static_cast<quint8>(byte) == 0xFF) {
        if (!device.getChar(&byte))
            return std::nullopt;
    }
    return static_cast<quint8>(byte);
}

bool JpegHeaderReader::isStandaloneMarker(quint8 marker) const
{
    return marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7);
}

bool JpegHeaderReader::isStartOfFrameMarker(quint8 marker) const
{
    const bool isDefineHuffmanOrArithmeticTable = marker == 0xC4 || marker == 0xC8 || marker == 0xCC;
    return marker >= 0xC0 && marker <= 0xCF && !isDefineHuffmanOrArithmeticTable;
}

void JpegHeaderReader::readExif(QIODevice& device, const Segment& segment, JpegHeader& header) const
{
    const QByteArray exifSignature("Exif\0\0", 6);
    const QByteArray payload = device.read(segment.payloadLength);
    if (payload.size() != segment.payloadLength || !payload.startsWith(exifSignature))
        return;
    header.exifTiffData = payload.mid(exifSignature.size());
    header.exifTiffOffset = segment.payloadOffset + exifSignature.size();
}

void JpegHeaderReader::readFrameSize(QIODevice& device, const Segment& segment, JpegHeader& header) const
{
    if (segment.payloadLength < 5)
        return;
    const QByteArray frame = device.read(5);
    if (frame.size() != 5)
        return;
    const quint16 height = qFromBigEndian<quint16>(frame.constData() + 1);
    const quint16 width = qFromBigEndian<quint16>(frame.constData() + 3);
    header.pixelSize = QSize(width, height);
}
