#include "metadata/JpegHeaderReader.h"
#include "support/TiffBuilder.h"

#include <QBuffer>
#include <QImage>
#include <QTest>

class JpegHeaderReaderTest : public QObject
{
    Q_OBJECT

private:
    QByteArray encodeImage(const QSize& size, const char* format) const
    {
        QImage image(size, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, format);
        return bytes;
    }

    std::optional<JpegHeader> readHeader(QByteArray bytes) const
    {
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        return JpegHeaderReader().read(buffer);
    }

private slots:
    void readsPixelSizeOfPlainJpeg()
    {
        const auto header = readHeader(encodeImage(QSize(64, 48), "JPG"));

        QVERIFY(header.has_value());
        QCOMPARE(header->pixelSize, QSize(64, 48));
        QVERIFY(header->exifTiffData.isEmpty());
    }

    void extractsExifSegment()
    {
        TiffBuilder builder;
        builder.addAscii(TiffBuilder::Directory::Exif, 0x9003, "2026:09:18 12:22:33");
        const QByteArray tiff = builder.build();
        const QByteArray jpeg = TiffBuilder::wrapInJpeg(tiff, encodeImage(QSize(32, 16), "JPG"));

        const auto header = readHeader(jpeg);

        QVERIFY(header.has_value());
        QCOMPARE(header->exifTiffData, tiff);
        QCOMPARE(jpeg.mid(header->exifTiffOffset, tiff.size()), tiff);
        QCOMPARE(header->pixelSize, QSize(32, 16));
    }

    void rejectsNonJpeg()
    {
        QVERIFY(!readHeader(encodeImage(QSize(8, 8), "PNG")).has_value());
    }

    void survivesTruncatedJpeg()
    {
        const QByteArray jpeg = encodeImage(QSize(32, 32), "JPG");
        for (qsizetype length = 0; length < 400 && length < jpeg.size(); ++length)
            readHeader(jpeg.left(length));
    }
};

QTEST_GUILESS_MAIN(JpegHeaderReaderTest)
#include "JpegHeaderReaderTest.moc"
