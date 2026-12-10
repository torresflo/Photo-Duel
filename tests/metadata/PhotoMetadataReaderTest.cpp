#include "metadata/PhotoMetadataReader.h"
#include "support/TiffBuilder.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

class PhotoMetadataReaderTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;

    QByteArray encodeImage(const QSize& size, const char* format) const
    {
        QImage image(size, QImage::Format_RGB32);
        image.fill(Qt::darkRed);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, format);
        return bytes;
    }

    QString writeFile(const QString& name, const QByteArray& bytes) const
    {
        const QString path = m_directory.filePath(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            qFatal("Cannot write test file %s", qPrintable(path));
        file.write(bytes);
        return path;
    }

private slots:
    void readsJpegWithExifAndThumbnail()
    {
        const QByteArray thumbnail = encodeImage(QSize(16, 12), "JPG");
        TiffBuilder builder;
        builder.addAscii(TiffBuilder::Directory::Exif, 0x9003, "2026:09:18 12:22:33");
        builder.setThumbnail(thumbnail);
        const QString path = writeFile("photo.jpg", TiffBuilder::wrapInJpeg(builder.build(), encodeImage(QSize(80, 60), "JPG")));

        const PhotoMetadata metadata = PhotoMetadataReader().read(path);

        QVERIFY(metadata.captureTime.has_value());
        QCOMPARE(metadata.pixelSize, QSize(80, 60));
        QVERIFY(metadata.embeddedThumbnail.has_value());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.seek(metadata.embeddedThumbnail->offset));
        const QByteArray thumbnailInFile = file.read(metadata.embeddedThumbnail->length);
        QCOMPARE(thumbnailInFile, thumbnail);
        QCOMPARE(QImage::fromData(thumbnailInFile).size(), QSize(16, 12));
    }

    void readsPngSize()
    {
        const QString path = writeFile("image.png", encodeImage(QSize(20, 10), "PNG"));

        const PhotoMetadata metadata = PhotoMetadataReader().read(path);

        QCOMPARE(metadata.pixelSize, QSize(20, 10));
        QVERIFY(!metadata.captureTime.has_value());
    }

    void returnsEmptyMetadataForMissingFile()
    {
        const PhotoMetadata metadata = PhotoMetadataReader().read(m_directory.filePath("missing.jpg"));
        QVERIFY(!metadata.pixelSize.isValid());
    }
};

QTEST_GUILESS_MAIN(PhotoMetadataReaderTest)
#include "PhotoMetadataReaderTest.moc"
