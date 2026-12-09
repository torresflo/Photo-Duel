#include "FolderScanner.h"
#include "PhotoMetadataReader.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QTextStream>
#include <QtConcurrent>

#include <algorithm>

struct InspectedPhoto
{
    PhotoFile file;
    PhotoMetadata metadata;
};

class FolderReport
{
public:
    explicit FolderReport(QList<InspectedPhoto> photos)
        : m_photos(std::move(photos))
    {
    }

    void print(QTextStream& output) const
    {
        output << "Photos:               " << m_photos.size() << "\n";
        output << "With capture time:    " << countWith([](const PhotoMetadata& m) { return m.captureTime.has_value(); }) << "\n";
        output << "With subseconds:      " << countWith([](const PhotoMetadata& m) { return m.captureTime && m.captureTime->time().msec() != 0; }) << " (non-zero ms)\n";
        output << "With UTC offset:      " << countWith([](const PhotoMetadata& m) { return m.captureTime && m.captureTime->timeSpec() == Qt::OffsetFromUTC; }) << "\n";
        output << "With GPS position:    " << countWith([](const PhotoMetadata& m) { return m.position.has_value(); }) << "\n";
        output << "With EXIF thumbnail:  " << countWith([](const PhotoMetadata& m) { return m.embeddedThumbnail.has_value(); }) << "\n";
        output << "With pixel size:      " << countWith([](const PhotoMetadata& m) { return m.pixelSize.isValid(); }) << "\n";
        printTimeGaps(output);
        printSamples(output);
    }

private:
    QList<InspectedPhoto> m_photos;

    qsizetype countWith(const std::function<bool(const PhotoMetadata&)>& predicate) const
    {
        return std::count_if(m_photos.cbegin(), m_photos.cend(),
                             [&](const InspectedPhoto& photo) { return predicate(photo.metadata); });
    }

    void printTimeGaps(QTextStream& output) const
    {
        QList<qint64> times;
        for (const InspectedPhoto& photo : m_photos) {
            if (photo.metadata.captureTime)
                times.append(photo.metadata.captureTime->toMSecsSinceEpoch());
        }
        std::sort(times.begin(), times.end());

        const QList<qint64> thresholdsMilliseconds{500, 1000, 3000, 10000, 60000};
        output << "Consecutive gaps:    ";
        for (const qint64 threshold : thresholdsMilliseconds) {
            qsizetype count = 0;
            for (qsizetype index = 1; index < times.size(); ++index)
                count += times[index] - times[index - 1] <= threshold ? 1 : 0;
            output << " <=" << threshold / 1000.0 << "s: " << count;
        }
        output << "\n";
    }

    void printSamples(QTextStream& output) const
    {
        output << "\nSamples:\n";
        const qsizetype step = std::max<qsizetype>(1, m_photos.size() / 5);
        for (qsizetype index = 0; index < m_photos.size(); index += step) {
            const InspectedPhoto& photo = m_photos[index];
            const PhotoMetadata& metadata = photo.metadata;
            output << "  " << QFileInfo(photo.file.path).fileName()
                   << " | " << (metadata.captureTime ? metadata.captureTime->toString(Qt::ISODateWithMs) : "no date")
                   << " | " << metadata.cameraMake << " " << metadata.cameraModel
                   << " | " << metadata.pixelSize.width() << "x" << metadata.pixelSize.height()
                   << " | orientation " << metadata.orientation;
            if (metadata.position)
                output << " | GPS " << metadata.position->latitude << ", " << metadata.position->longitude;
            if (metadata.embeddedThumbnail)
                output << " | thumbnail " << metadata.embeddedThumbnail->length << " B";
            output << "\n";
        }
    }
};

int main(int argc, char* argv[])
{
    QCoreApplication application(argc, argv);
    QTextStream output(stdout);
    if (argc < 2) {
        output << "Usage: PhotoDuelInspect <folder>\n";
        return 1;
    }

    QElapsedTimer timer;
    timer.start();
    const QList<PhotoFile> files = FolderScanner().listPhotos(QString::fromLocal8Bit(argv[1]));
    const qint64 listingMilliseconds = timer.restart();

    const QList<InspectedPhoto> photos = QtConcurrent::blockingMapped(files, [](const PhotoFile& file) {
        return InspectedPhoto{file, PhotoMetadataReader().read(file.path)};
    });
    const qint64 metadataMilliseconds = timer.elapsed();

    output << "Listing:  " << listingMilliseconds << " ms\n";
    output << "Metadata: " << metadataMilliseconds << " ms\n";
    FolderReport(photos).print(output);
    return 0;
}
