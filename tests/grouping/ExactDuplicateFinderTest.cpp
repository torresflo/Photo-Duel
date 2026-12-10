#include "grouping/ExactDuplicateFinder.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class ExactDuplicateFinderTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_directory;

    PhotoRecord writePhoto(const QString& name, const QByteArray& content) const
    {
        const QString path = m_directory.filePath(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            qFatal("Cannot write test file %s", qPrintable(path));
        file.write(content);
        PhotoRecord photo;
        photo.file.path = path;
        photo.file.size = content.size();
        return photo;
    }

private slots:
    void findsIdenticalFilesOnly()
    {
        const QList<PhotoRecord> photos{
            writePhoto("a.jpg", "same content"),
            writePhoto("b.jpg", "other content"),
            writePhoto("c.jpg", "same content"),
            writePhoto("d.jpg", "same contenT"),
        };

        const QList<QList<qsizetype>> duplicates = ExactDuplicateFinder().find(photos);

        QCOMPARE(duplicates, (QList<QList<qsizetype>>{{0, 2}}));
    }
};

QTEST_GUILESS_MAIN(ExactDuplicateFinderTest)
#include "ExactDuplicateFinderTest.moc"
