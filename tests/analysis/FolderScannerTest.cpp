#include "analysis/FolderScanner.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class FolderScannerTest : public QObject
{
    Q_OBJECT

private:
    void createFile(const QString& path, qsizetype size) const
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray(size, 'x'));
    }

private slots:
    void listsOnlyPhotosAtTopLevelSortedByName()
    {
        QTemporaryDir directory;
        QDir(directory.path()).mkdir("subfolder");
        createFile(directory.filePath("c.jpeg"), 3);
        createFile(directory.filePath("B.JPG"), 2);
        createFile(directory.filePath("a.jpg"), 1);
        createFile(directory.filePath("d.png"), 4);
        createFile(directory.filePath("e.mp4"), 5);
        createFile(directory.filePath("subfolder/f.jpg"), 6);

        const QList<PhotoFile> photos = FolderScanner().listPhotos(directory.path());

        QStringList names;
        for (const PhotoFile& photo : photos)
            names.append(QFileInfo(photo.path).fileName());
        QCOMPARE(names, QStringList({"a.jpg", "B.JPG", "c.jpeg", "d.png"}));
        QCOMPARE(photos[1].size, 2);
        QVERIFY(photos[0].lastModified.isValid());
    }
};

QTEST_GUILESS_MAIN(FolderScannerTest)
#include "FolderScannerTest.moc"
