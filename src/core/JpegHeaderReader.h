#pragma once

#include <QByteArray>
#include <QIODevice>
#include <QSize>

#include <optional>

struct JpegHeader
{
    QByteArray exifTiffData;
    qint64 exifTiffOffset = 0;
    QSize pixelSize;
};

class JpegHeaderReader
{
public:
    std::optional<JpegHeader> read(QIODevice& device) const;

private:
    struct Segment
    {
        quint8 marker = 0;
        qint64 payloadOffset = 0;
        qint64 payloadLength = 0;
    };

    static constexpr quint8 markerStartOfScan = 0xDA;
    static constexpr quint8 markerEndOfImage = 0xD9;
    static constexpr quint8 markerApplication1 = 0xE1;

    std::optional<Segment> readNextSegment(QIODevice& device) const;
    std::optional<quint8> readMarker(QIODevice& device) const;
    bool isStandaloneMarker(quint8 marker) const;
    bool isStartOfFrameMarker(quint8 marker) const;
    void readExif(QIODevice& device, const Segment& segment, JpegHeader& header) const;
    void readFrameSize(QIODevice& device, const Segment& segment, JpegHeader& header) const;
};
