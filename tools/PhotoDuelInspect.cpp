#include "FolderAnalyzer.h"
#include "ThumbnailLoader.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMap>
#include <QTextStream>

#include <algorithm>
#include <functional>

class FolderReport
{
public:
    explicit FolderReport(const FolderAnalysis& analysis)
        : m_photos(analysis.photos)
        , m_groups(analysis.groups)
    {
    }

    void print(QTextStream& output) const
    {
        output << "Photos:               " << m_photos.size() << "\n";
        output << "With capture time:    " << countWith([](const PhotoMetadata& metadata) { return metadata.captureTime.has_value(); }) << "\n";
        output << "With subseconds:      " << countWith([](const PhotoMetadata& metadata) { return metadata.captureTime && metadata.captureTime->time().msec() != 0; }) << " (non-zero ms)\n";
        output << "With UTC offset:      " << countWith([](const PhotoMetadata& metadata) { return metadata.captureTime && metadata.captureTime->timeSpec() == Qt::OffsetFromUTC; }) << "\n";
        output << "With GPS position:    " << countWith([](const PhotoMetadata& metadata) { return metadata.position.has_value(); }) << "\n";
        output << "With EXIF thumbnail:  " << countWith([](const PhotoMetadata& metadata) { return metadata.embeddedThumbnail.has_value(); }) << "\n";
        output << "With pixel size:      " << countWith([](const PhotoMetadata& metadata) { return metadata.pixelSize.isValid(); }) << "\n";
        printTimeGaps(output);
        printGroups(output);
        printThumbnailTimings(output);
        printSamples(output);
    }

private:
    QList<PhotoRecord> m_photos;
    QList<PhotoGroup> m_groups;

    qsizetype countWith(const std::function<bool(const PhotoMetadata&)>& predicate) const
    {
        return std::count_if(m_photos.cbegin(), m_photos.cend(),
                             [&](const PhotoRecord& photo) { return predicate(photo.metadata); });
    }

    void printTimeGaps(QTextStream& output) const
    {
        QList<qint64> times;
        for (const PhotoRecord& photo : m_photos)
            times.append(photo.timestampMilliseconds());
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

    void printGroups(QTextStream& output) const
    {
        const qsizetype largestBucket = 10;
        QMap<qsizetype, qsizetype> groupCountBySize;
        qsizetype groupedPhotos = 0;
        for (const PhotoGroup& group : m_groups) {
            groupCountBySize[std::min(group.photoIndexes.size(), largestBucket)] += 1;
            groupedPhotos += group.photoIndexes.size();
        }
        output << "Groups:               " << m_groups.size() << " (" << groupedPhotos << " photos)\n";
        output << "Group sizes:         ";
        for (auto entry = groupCountBySize.cbegin(); entry != groupCountBySize.cend(); ++entry)
            output << " " << entry.key() << (entry.key() == largestBucket ? "+" : "") << ":" << entry.value();
        output << "\n";
        printLargestGroups(output);
    }

    void printLargestGroups(QTextStream& output) const
    {
        QList<PhotoGroup> largest = m_groups;
        std::sort(largest.begin(), largest.end(), [](const PhotoGroup& first, const PhotoGroup& second) {
            return first.photoIndexes.size() > second.photoIndexes.size();
        });
        output << "Largest groups:\n";
        for (const PhotoGroup& group : largest.first(std::min<qsizetype>(10, largest.size()))) {
            const PhotoRecord& first = m_photos[group.photoIndexes.first()];
            const PhotoRecord& last = m_photos[group.photoIndexes.last()];
            output << "  " << group.photoIndexes.size() << " photos over "
                   << (last.timestampMilliseconds() - first.timestampMilliseconds()) / 1000.0 << " s from "
                   << QFileInfo(first.file.path).fileName() << "\n";
        }
    }

    void printThumbnailTimings(QTextStream& output) const
    {
        const qsizetype sampleCount = std::min<qsizetype>(30, m_photos.size());
        if (sampleCount == 0)
            return;
        const qsizetype step = m_photos.size() / sampleCount;
        const ThumbnailLoader loader;
        QElapsedTimer timer;
        qint64 embeddedNanoseconds = 0;
        qint64 decodedNanoseconds = 0;
        QSize embeddedSize;
        for (qsizetype sample = 0; sample < sampleCount; ++sample) {
            const PhotoRecord& photo = m_photos[sample * step];
            timer.start();
            embeddedSize = loader.loadEmbedded(photo).size();
            embeddedNanoseconds += timer.nsecsElapsed();
            timer.start();
            loader.decodeScaled(photo.file.path, QSize(400, 400));
            decodedNanoseconds += timer.nsecsElapsed();
        }
        output << "Thumbnail (1 thread): embedded " << embeddedNanoseconds / sampleCount / 1000000.0 << " ms ("
               << embeddedSize.width() << "x" << embeddedSize.height() << "), scaled decode 400px "
               << decodedNanoseconds / sampleCount / 1000000.0 << " ms\n";
    }

    void printSamples(QTextStream& output) const
    {
        output << "\nSamples:\n";
        const qsizetype step = std::max<qsizetype>(1, m_photos.size() / 5);
        for (qsizetype index = 0; index < m_photos.size(); index += step) {
            const PhotoRecord& photo = m_photos[index];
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
    const FolderAnalysis analysis = FolderAnalyzer().analyze(QString::fromLocal8Bit(argv[1]));
    output << "Analysis (list + metadata + duplicates + grouping): " << timer.elapsed() << " ms\n";
    FolderReport(analysis).print(output);
    return 0;
}
