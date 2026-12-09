#include "FolderAnalyzer.h"
#include "GeoDistance.h"
#include "PerceptualHasher.h"
#include "PhotoImageLoader.h"

#include <QGuiApplication>
#include <QPainter>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMap>
#include <QTextStream>

#include <algorithm>
#include <functional>
#include <numeric>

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
        QList<qsizetype> largest(m_groups.size());
        std::iota(largest.begin(), largest.end(), 0);
        std::sort(largest.begin(), largest.end(), [this](qsizetype first, qsizetype second) {
            return m_groups[first].photoIndexes.size() > m_groups[second].photoIndexes.size();
        });
        output << "Largest groups:\n";
        for (const qsizetype groupIndex : largest.first(std::min<qsizetype>(10, largest.size()))) {
            const PhotoGroup& group = m_groups[groupIndex];
            const PhotoRecord& first = m_photos[group.photoIndexes.first()];
            const PhotoRecord& last = m_photos[group.photoIndexes.last()];
            output << "  #" << groupIndex + 1 << ": " << group.photoIndexes.size() << " photos over "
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
        const PhotoImageLoader loader;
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

struct LinkedPair
{
    qsizetype previous = 0;
    qsizetype next = 0;
    int distance = 0;
};

class GroupingStudy
{
public:
    GroupingStudy(const FolderAnalysis& analysis, qint64 minimumGapMilliseconds, qint64 maximumGapMilliseconds)
        : m_photos(analysis.photos)
        , m_minimumGapMilliseconds(minimumGapMilliseconds)
        , m_maximumGapMilliseconds(maximumGapMilliseconds)
        , m_pairs(collectLinkedPairs())
    {
    }

    void print(QTextStream& output) const
    {
        const QList<int> bucketLimits{4, 8, 10, 12, 14, 16, 20, 24, 32, 64};
        output << "Hash distance of GPS-close pairs with gap in ]" << m_minimumGapMilliseconds / 1000.0 << " s, "
               << m_maximumGapMilliseconds / 1000.0 << " s] (" << m_pairs.size() << " pairs):\n ";
        int previousLimit = -1;
        for (const int limit : bucketLimits) {
            const auto count = std::count_if(m_pairs.cbegin(), m_pairs.cend(), [&](const LinkedPair& pair) {
                return pair.distance > previousLimit && pair.distance <= limit;
            });
            output << " " << previousLimit + 1 << "-" << limit << ":" << count;
            previousLimit = limit;
        }
        output << "\nGroups by threshold H:";
        for (const int threshold : {12, 20, 26, 30, 34, 40, 64}) {
            GroupingParameters parameters;
            parameters.maximumHashDistance = threshold;
            const QList<PhotoGroup> groups = PhotoGrouper(parameters).group(m_photos, {});
            qsizetype groupedPhotos = 0;
            for (const PhotoGroup& group : groups)
                groupedPhotos += group.photoIndexes.size();
            output << " H" << threshold << "=" << groups.size() << "/" << groupedPhotos;
        }
        output << " (groups/photos)\nGroups by time gap T (default H):";
        for (const qint64 seconds : {3, 5, 7, 10, 15}) {
            GroupingParameters parameters;
            parameters.maximumTimeGapMilliseconds = seconds * 1000;
            const QList<PhotoGroup> groups = PhotoGrouper(parameters).group(m_photos, {});
            qsizetype groupedPhotos = 0;
            qsizetype largestGroup = 0;
            for (const PhotoGroup& group : groups) {
                groupedPhotos += group.photoIndexes.size();
                largestGroup = std::max(largestGroup, group.photoIndexes.size());
            }
            output << " T" << seconds << "s=" << groups.size() << "/" << groupedPhotos << " (max " << largestGroup << ")";
        }
        output << "\n";
    }

    void writeContactSheet(const QString& outputPath, const QList<int>& targetDistances) const
    {
        const QSize thumbnailSize(240, 180);
        const int labelWidth = 60;
        const int pairsPerRow = 3;
        const int rowWidth = pairsPerRow * (2 * thumbnailSize.width() + labelWidth);
        QImage sheet(rowWidth, targetDistances.size() * thumbnailSize.height(), QImage::Format_RGB32);
        sheet.fill(Qt::black);
        QPainter painter(&sheet);
        painter.setPen(Qt::yellow);
        painter.setFont(QFont("Arial", 16, QFont::Bold));
        const PhotoImageLoader loader;
        for (qsizetype row = 0; row < targetDistances.size(); ++row) {
            const QList<LinkedPair> pairs = pairsAtDistance(targetDistances[row], pairsPerRow);
            for (qsizetype column = 0; column < pairs.size(); ++column) {
                const QPoint origin(column * (2 * thumbnailSize.width() + labelWidth), row * thumbnailSize.height());
                painter.drawText(QRect(origin, QSize(labelWidth, thumbnailSize.height())), Qt::AlignCenter,
                                 QString::number(pairs[column].distance));
                const QPoint firstImage = origin + QPoint(labelWidth, 0);
                painter.drawImage(firstImage, loader.load(m_photos[pairs[column].previous], thumbnailSize,
                                                          PhotoImageLoader::Source::PreferEmbedded));
                painter.drawImage(firstImage + QPoint(thumbnailSize.width(), 0),
                                  loader.load(m_photos[pairs[column].next], thumbnailSize,
                                              PhotoImageLoader::Source::PreferEmbedded));
            }
        }
        painter.end();
        sheet.save(outputPath);
    }

private:
    QList<PhotoRecord> m_photos;
    qint64 m_minimumGapMilliseconds = 0;
    qint64 m_maximumGapMilliseconds = 0;
    QList<LinkedPair> m_pairs;

    QList<LinkedPair> collectLinkedPairs() const
    {
        const GroupingParameters defaults;
        QList<qsizetype> order(m_photos.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](qsizetype first, qsizetype second) {
            return m_photos[first].timestampMilliseconds() < m_photos[second].timestampMilliseconds();
        });
        QList<LinkedPair> pairs;
        for (qsizetype position = 1; position < order.size(); ++position) {
            const PhotoRecord& previous = m_photos[order[position - 1]];
            const PhotoRecord& next = m_photos[order[position]];
            const qint64 gap = next.timestampMilliseconds() - previous.timestampMilliseconds();
            const bool isClose = gap > m_minimumGapMilliseconds && gap <= m_maximumGapMilliseconds
                && (!previous.metadata.position || !next.metadata.position
                    || GeoDistance::metersBetween(*previous.metadata.position, *next.metadata.position)
                        <= defaults.maximumDistanceMeters);
            if (isClose && previous.perceptualHash && next.perceptualHash)
                pairs.append(LinkedPair{order[position - 1], order[position],
                                        PerceptualHasher::distance(*previous.perceptualHash, *next.perceptualHash)});
        }
        return pairs;
    }

    QList<LinkedPair> pairsAtDistance(int distance, qsizetype count) const
    {
        QList<LinkedPair> matching;
        for (const LinkedPair& pair : m_pairs) {
            if (pair.distance == distance)
                matching.append(pair);
        }
        QList<LinkedPair> spread;
        const qsizetype step = std::max<qsizetype>(1, matching.size() / count);
        for (qsizetype index = 0; index < matching.size() && spread.size() < count; index += step)
            spread.append(matching[index]);
        return spread;
    }
};

int main(int argc, char* argv[])
{
    QGuiApplication application(argc, argv);
    QTextStream output(stdout);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addPositionalArgument("folder", "Folder to analyze.");
    const QCommandLineOption sheetOption("sheet", "Write a contact sheet of photo pairs to <file>.", "file");
    const QCommandLineOption distancesOption("distances", "Hash distances shown in the contact sheet.", "list",
                                             "6,10,14,18,22,26,30,34");
    const QCommandLineOption gapOption("gap", "Time gap range of studied pairs, in milliseconds.", "minimum,maximum",
                                       "0,3000");
    parser.addOptions({sheetOption, distancesOption, gapOption});
    parser.process(application);
    if (parser.positionalArguments().isEmpty())
        parser.showHelp(1);
    const QString folderPath = parser.positionalArguments().first();

    QElapsedTimer timer;
    timer.start();
    qint64 photosReadMilliseconds = -1;
    qint64 firstGroupsMilliseconds = -1;
    AnalysisCallbacks callbacks;
    callbacks.photosRead = [&](const QList<PhotoRecord>&) { photosReadMilliseconds = timer.elapsed(); };
    callbacks.groupsFound = [&](const QList<PhotoGroup>&) {
        if (firstGroupsMilliseconds < 0)
            firstGroupsMilliseconds = timer.elapsed();
    };
    const FolderAnalysis analysis = FolderAnalyzer().analyze(folderPath, callbacks);
    output << "Photos read after " << photosReadMilliseconds << " ms, first groups after " << firstGroupsMilliseconds
           << " ms\n";
    output << "Analysis (list + metadata + duplicates + hashes + grouping): " << timer.elapsed() << " ms\n";
    FolderReport(analysis).print(output);

    const QStringList gapRange = parser.value(gapOption).split(',');
    const qint64 maximumGap = gapRange.value(1).toLongLong();
    GroupingParameters studyParameters;
    studyParameters.maximumTimeGapMilliseconds = std::max<qint64>(maximumGap, 15000);
    const FolderAnalysis widerAnalysis = FolderAnalyzer(studyParameters).analyze(folderPath);
    const GroupingStudy study(widerAnalysis, gapRange.value(0).toLongLong(), maximumGap);
    study.print(output);
    if (parser.isSet(sheetOption)) {
        QList<int> distances;
        for (const QString& distance : parser.value(distancesOption).split(','))
            distances.append(distance.toInt());
        study.writeContactSheet(parser.value(sheetOption), distances);
    }
    return 0;
}
