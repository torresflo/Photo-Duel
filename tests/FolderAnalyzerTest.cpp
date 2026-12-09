#include "FolderAnalyzer.h"
#include "TiffBuilder.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

class FolderAnalyzerTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;

    void writeJpeg(const QString& name, const QString& captureTime, Qt::GlobalColor color) const
    {
        QImage image(64, 48, QImage::Format_RGB32);
        image.fill(color);
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "JPG");

        TiffBuilder builder;
        builder.addAscii(TiffBuilder::Directory::Exif, 0x9003, captureTime);
        QFile file(m_directory.filePath(name));
        if (!file.open(QIODevice::WriteOnly))
            qFatal("Cannot write test file");
        file.write(TiffBuilder::wrapInJpeg(builder.build(), jpeg));
    }

private slots:
    void groupsBurstAndIgnoresIsolatedPhoto()
    {
        writeJpeg("burst-1.jpg", "2026:09:18 12:00:00", Qt::red);
        writeJpeg("burst-2.jpg", "2026:09:18 12:00:01", Qt::green);
        writeJpeg("burst-3.jpg", "2026:09:18 12:00:02", Qt::blue);
        writeJpeg("alone.jpg", "2026:09:18 13:00:00", Qt::yellow);

        const FolderAnalysis analysis = FolderAnalyzer().analyze(m_directory.path());

        QCOMPARE(analysis.photos.size(), 4);
        QCOMPARE(analysis.groups.size(), 1);
        QStringList names;
        for (const qsizetype index : analysis.groups.first().photoIndexes)
            names.append(QFileInfo(analysis.photos[index].file.path).fileName());
        QCOMPARE(names, QStringList({"burst-1.jpg", "burst-2.jpg", "burst-3.jpg"}));
    }
};

QTEST_GUILESS_MAIN(FolderAnalyzerTest)
#include "FolderAnalyzerTest.moc"
