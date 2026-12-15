#include "FaceLabelStudy.h"
#include "analysis/FolderAnalyzer.h"
#include "comparison/BestPhotoPicker.h"
#include "comparison/BlinkFinder.h"
#include "faces/FaceAnalyzer.h"
#include "imaging/PerceptualHasher.h"
#include "loading/PhotoImageLoader.h"
#include "grouping/PhotoMatcher.h"
#include "imaging/SharpnessEstimator.h"

#include <QGuiApplication>
#include <QPainter>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QtConcurrent>
#include <QMap>
#include <QTextStream>

#include <algorithm>
#include <functional>
#include <limits>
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
        output << "With lens model:      " << countWith([](const PhotoMetadata& metadata) { return !metadata.lensModel.isEmpty(); }) << "\n";
        output << "With 35 mm focal:     " << countWith([](const PhotoMetadata& metadata) { return metadata.equivalentFocalLengthMillimeters.has_value(); }) << "\n";
        output << "With digital zoom:    " << countWith([](const PhotoMetadata& metadata) { return metadata.digitalZoomRatio.has_value(); }) << "\n";
        printShootingSettings(output);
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

    void printShootingSettings(QTextStream& output) const
    {
        QMap<QString, qsizetype> photosByLens;
        QMap<QString, qsizetype> photosByZoom;
        QMap<QString, qsizetype> photosByShape;
        for (const PhotoRecord& photo : m_photos) {
            const PhotoMetadata& metadata = photo.metadata;
            photosByLens[metadata.cameraModel + " / " + metadata.lensModel] += 1;
            photosByZoom[QString("%1 mm x%2")
                             .arg(metadata.equivalentFocalLengthMillimeters.value_or(0), 3)
                             .arg(metadata.digitalZoomRatio.value_or(0), 0, 'f', 1)] += 1;
            const QSize size = photo.orientedPixelSize();
            photosByShape[size.isEmpty() ? "unknown" : size.width() > size.height() ? "landscape"
                                                      : size.width() < size.height() ? "portrait" : "square"] += 1;
        }
        printCounts(output, "Camera / lens:", photosByLens);
        printCounts(output, "35 mm focal x digital zoom:", photosByZoom);
        printCounts(output, "Frame shapes:", photosByShape);
    }

    void printCounts(QTextStream& output, const QString& title, const QMap<QString, qsizetype>& counts) const
    {
        output << title << "\n";
        for (auto entry = counts.cbegin(); entry != counts.cend(); ++entry)
            output << "  " << entry.value() << "\t" << entry.key() << "\n";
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
    int hashDistance = 0;
    int colorDifference = 0;

    int measure(bool isColor) const { return isColor ? colorDifference : hashDistance; }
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
        output << "Consecutive pairs with gap in ]" << m_minimumGapMilliseconds / 1000.0 << " s, "
               << m_maximumGapMilliseconds / 1000.0 << " s] passing position, shape, camera and zoom rules ("
               << m_pairs.size() << " pairs).\nRows: hash distance H; columns: color difference C (%).\n";
        printPairTable(output);
        output << "Groups by threshold H:";
        for (const int threshold : {12, 20, 26, 30, 34, 40, 64}) {
            GroupingParameters parameters;
            parameters.maximumHashDistance = threshold;
            output << " H" << threshold << "=" << describeGroups(parameters);
        }
        output << " (groups/photos)\nGroups by threshold C:";
        for (const int threshold : {10, 20, 30, 40, 50, 60, 100}) {
            GroupingParameters parameters;
            parameters.maximumColorDifferencePercent = threshold;
            output << " C" << threshold << "=" << describeGroups(parameters);
        }
        output << "\nGroups with one rule removed: all rules=" << describeGroups(GroupingParameters{});
        const QList<std::pair<const char*, bool GroupingParameters::*>> switches{
            {"window", &GroupingParameters::comparesWholeTimeWindow},
            {"distance", &GroupingParameters::splitsByDistance},
            {"zoom", &GroupingParameters::splitsByZoom},
            {"orientation", &GroupingParameters::splitsByOrientation},
            {"camera", &GroupingParameters::splitsByCamera},
            {"lens", &GroupingParameters::splitsByLens},
            {"shape", &GroupingParameters::splitsByHashDistance},
            {"color", &GroupingParameters::splitsByColorDifference}};
        for (const auto& [name, enabled] : switches) {
            GroupingParameters parameters;
            parameters.*enabled = false;
            output << " " << name << "=" << describeGroups(parameters);
        }
        output << "\nGroups by time gap T (default H):";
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

    void writeContactSheet(const QString& outputPath, const QList<int>& targetDistances, bool isColor) const
    {
        const QSize thumbnailSize(240, 180);
        const int labelWidth = 70;
        const int pairsPerRow = 3;
        const int rowWidth = pairsPerRow * (2 * thumbnailSize.width() + labelWidth);
        QImage sheet(rowWidth, targetDistances.size() * thumbnailSize.height(), QImage::Format_RGB32);
        sheet.fill(Qt::black);
        QPainter painter(&sheet);
        painter.setPen(Qt::yellow);
        painter.setFont(QFont("Arial", 16, QFont::Bold));
        const PhotoImageLoader loader;
        for (qsizetype row = 0; row < targetDistances.size(); ++row) {
            const QList<LinkedPair> pairs = pairsAtDistance(targetDistances[row], pairsPerRow, isColor);
            for (qsizetype column = 0; column < pairs.size(); ++column) {
                const QPoint origin(column * (2 * thumbnailSize.width() + labelWidth), row * thumbnailSize.height());
                painter.drawText(QRect(origin, QSize(labelWidth, thumbnailSize.height())), Qt::AlignCenter,
                                 QString("H%1\nC%2").arg(pairs[column].hashDistance).arg(pairs[column].colorDifference));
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

    QString describeGroups(const GroupingParameters& parameters) const
    {
        const QList<PhotoGroup> groups = PhotoGrouper(parameters).group(m_photos, {});
        qsizetype groupedPhotos = 0;
        for (const PhotoGroup& group : groups)
            groupedPhotos += group.photoIndexes.size();
        return QString("%1/%2").arg(groups.size()).arg(groupedPhotos);
    }

    void printPairTable(QTextStream& output) const
    {
        const QList<int> hashLimits{8, 12, 16, 20, 24, 30, 36, 64};
        const QList<int> colorLimits{5, 10, 15, 20, 30, 40, 50, 60, 100};
        output << "        ";
        int previousColorLimit = -1;
        for (const int colorLimit : colorLimits) {
            output << QString("C%1-%2").arg(previousColorLimit + 1).arg(colorLimit).leftJustified(9);
            previousColorLimit = colorLimit;
        }
        output << "\n";
        int previousHashLimit = -1;
        for (const int hashLimit : hashLimits) {
            output << QString("H%1-%2").arg(previousHashLimit + 1).arg(hashLimit).leftJustified(8);
            previousColorLimit = -1;
            for (const int colorLimit : colorLimits) {
                const auto count = std::count_if(m_pairs.cbegin(), m_pairs.cend(), [&](const LinkedPair& pair) {
                    return pair.hashDistance > previousHashLimit && pair.hashDistance <= hashLimit
                        && pair.colorDifference > previousColorLimit && pair.colorDifference <= colorLimit;
                });
                output << QString::number(count).leftJustified(9);
                previousColorLimit = colorLimit;
            }
            output << "\n";
            previousHashLimit = hashLimit;
        }
    }

    QList<LinkedPair> collectLinkedPairs() const
    {
        GroupingParameters metadataOnly;
        metadataOnly.splitsByHashDistance = false;
        metadataOnly.splitsByColorDifference = false;
        const PhotoMatcher matcher(metadataOnly);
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
                && matcher.matches(previous, next);
            if (isClose && previous.perceptualHash && next.perceptualHash && previous.colorHistogram && next.colorHistogram)
                pairs.append(LinkedPair{order[position - 1], order[position],
                                        PerceptualHasher::distance(*previous.perceptualHash, *next.perceptualHash),
                                        previous.colorHistogram->differencePercent(*next.colorHistogram)});
        }
        return pairs;
    }

    QList<LinkedPair> pairsAtDistance(int distance, qsizetype count, bool isColor) const
    {
        QList<LinkedPair> matching;
        for (const LinkedPair& pair : m_pairs) {
            if (pair.measure(isColor) == distance)
                matching.append(pair);
        }
        QList<LinkedPair> spread;
        const qsizetype step = std::max<qsizetype>(1, matching.size() / count);
        for (qsizetype index = 0; index < matching.size() && spread.size() < count; index += step)
            spread.append(matching[index]);
        return spread;
    }
};

struct SharpnessSample
{
    qsizetype photoIndex = 0;
    double sharpestTiles = 0.0;
    double allTiles = 0.0;
};

class SharpnessStudy
{
public:
    explicit SharpnessStudy(const FolderAnalysis& analysis)
        : m_analysis(analysis)
    {
    }

    void measureTiming(QTextStream& output) const
    {
        QList<qsizetype> grouped;
        for (const PhotoGroup& group : m_analysis.groups)
            grouped.append(group.photoIndexes);
        grouped.resize(std::min<qsizetype>(grouped.size(), 200));
        QElapsedTimer timer;
        timer.start();
        QtConcurrent::blockingMapped(grouped, [this](qsizetype photoIndex) { return sample(photoIndex); });
        output << "Sharpness of " << grouped.size() << " grouped photos (parallel): " << timer.elapsed() << " ms, "
               << QString::number(double(timer.elapsed()) / grouped.size(), 'f', 1) << " ms per photo\n";
    }

    QList<int> mostContrastedGroups(qsizetype count, QTextStream& output) const
    {
        QList<qsizetype> similarGroups;
        for (qsizetype row = 0; row < m_analysis.groups.size(); ++row) {
            const QList<qsizetype>& indexes = m_analysis.groups[row].photoIndexes;
            if (indexes.size() <= 6 && maximumHashDistance(indexes) <= 14)
                similarGroups.append(row);
        }
        const QList<double> ratios = QtConcurrent::blockingMapped(similarGroups, [this](qsizetype row) {
            const QList<qsizetype>& indexes = m_analysis.groups[row].photoIndexes;
            double minimum = std::numeric_limits<double>::max();
            double maximum = 0.0;
            for (const qsizetype photoIndex : indexes) {
                const double score = sample(photoIndex).sharpestTiles;
                minimum = std::min(minimum, score);
                maximum = std::max(maximum, score);
            }
            return minimum > 0.0 ? maximum / minimum : 0.0;
        });
        QList<qsizetype> order(similarGroups.size());
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&ratios](qsizetype a, qsizetype b) { return ratios[a] > ratios[b]; });
        output << similarGroups.size() << " groups with near-identical framing; best/worst sharpness ratio:";
        for (const double limit : {1.05, 1.1, 1.2, 1.5, 2.0}) {
            const auto above = std::count_if(ratios.cbegin(), ratios.cend(), [limit](double ratio) { return ratio > limit; });
            output << " >" << limit << ":" << above;
        }
        output << "\n";
        QList<int> rows;
        for (qsizetype position = 0; position < order.size() && rows.size() < count; position += 2)
            rows.append(int(similarGroups[order[position]]) + 1);
        return rows;
    }

    void writeSheet(const QString& outputPath, const QList<int>& groupRows, QTextStream& output) const
    {
        const QSize cellSize(400, 300);
        const int maximumColumns = 6;
        QImage sheet(maximumColumns * cellSize.width(), groupRows.size() * cellSize.height(), QImage::Format_RGB32);
        sheet.fill(Qt::black);
        QPainter painter(&sheet);
        painter.setFont(QFont("Arial", 13, QFont::Bold));
        for (qsizetype row = 0; row < groupRows.size(); ++row) {
            const PhotoGroup& group = m_analysis.groups[groupRows[row] - 1];
            const QList<qsizetype> shown = group.photoIndexes.mid(0, maximumColumns);
            const QList<SharpnessSample> samples = QtConcurrent::blockingMapped(
                shown, [this](qsizetype photoIndex) { return sample(photoIndex); });
            const SharpnessSample bestTiles = *std::max_element(samples.cbegin(), samples.cend(), [](auto& a, auto& b) { return a.sharpestTiles < b.sharpestTiles; });
            const SharpnessSample bestAll = *std::max_element(samples.cbegin(), samples.cend(), [](auto& a, auto& b) { return a.allTiles < b.allTiles; });
            output << "#" << groupRows[row] << ":";
            for (qsizetype column = 0; column < samples.size(); ++column) {
                const SharpnessSample& current = samples[column];
                const QPoint origin(column * cellSize.width(), row * cellSize.height());
                painter.drawImage(origin, centerCrop(current.photoIndex, cellSize));
                const QString label = QString("%1%2 top %3 / all %4%5")
                                          .arg(column + 1)
                                          .arg(current.photoIndex == bestTiles.photoIndex ? " *" : "")
                                          .arg(current.sharpestTiles, 0, 'f', 0)
                                          .arg(current.allTiles, 0, 'f', 0)
                                          .arg(current.photoIndex == bestAll.photoIndex ? " +" : "");
                painter.fillRect(QRect(origin, QSize(cellSize.width(), 24)), QColor(0, 0, 0, 170));
                painter.setPen(current.photoIndex == bestTiles.photoIndex ? Qt::yellow : Qt::white);
                painter.drawText(QRect(origin + QPoint(6, 0), QSize(cellSize.width(), 24)), Qt::AlignVCenter, label);
                output << " " << qRound(current.sharpestTiles) << "/" << qRound(current.allTiles);
            }
            output << "\n";
        }
        painter.end();
        sheet.save(outputPath);
    }

private:
    const FolderAnalysis& m_analysis;

    SharpnessSample sample(qsizetype photoIndex) const
    {
        const int side = SharpnessEstimator::analyzedLongSide;
        const QImage image = PhotoImageLoader().decodeScaled(m_analysis.photos[photoIndex].file.path, QSize(side, side));
        const QList<double> variances = SharpnessEstimator().tileVariances(image);
        const double mean = variances.isEmpty() ? 0.0 : std::accumulate(variances.cbegin(), variances.cend(), 0.0) / variances.size();
        return SharpnessSample{photoIndex, SharpnessEstimator().score(image), mean};
    }

    int maximumHashDistance(const QList<qsizetype>& indexes) const
    {
        int maximum = 0;
        for (const qsizetype first : indexes) {
            for (const qsizetype second : indexes) {
                const auto& firstHash = m_analysis.photos[first].perceptualHash;
                const auto& secondHash = m_analysis.photos[second].perceptualHash;
                if (firstHash && secondHash)
                    maximum = std::max(maximum, PerceptualHasher::distance(*firstHash, *secondHash));
            }
        }
        return maximum;
    }

    QImage centerCrop(qsizetype photoIndex, const QSize& size) const
    {
        const QImage screen = PhotoImageLoader().decodeScaled(m_analysis.photos[photoIndex].file.path, QSize(2048, 2048));
        const QRect crop(QPoint((screen.width() - size.width()) / 2, (screen.height() - size.height()) / 2), size);
        return screen.copy(crop);
    }
};

class FaceStudy
{
public:
    explicit FaceStudy(const FolderAnalysis& analysis)
        : m_analysis(analysis)
    {
    }

    void measureTiming(QTextStream& output) const
    {
        QList<qsizetype> grouped;
        for (const PhotoGroup& group : m_analysis.groups)
            grouped.append(group.photoIndexes);
        grouped.resize(std::min<qsizetype>(grouped.size(), 200));
        const FaceAnalyzer analyzer;
        const int side = SharpnessEstimator::analyzedLongSide;
        QElapsedTimer timer;
        timer.start();
        QtConcurrent::blockingMapped(grouped, [this, &analyzer, side](qsizetype photoIndex) {
            const QString& path = m_analysis.photos[photoIndex].file.path;
            return analyzer.analyze(PhotoImageLoader().decodeScaled(path, QSize(side, side)), path);
        });
        output << "Faces of " << grouped.size() << " grouped photos (parallel, decode included): " << timer.elapsed()
               << " ms, " << QString::number(double(timer.elapsed()) / grouped.size(), 'f', 1) << " ms per photo\n";
    }

    QList<qsizetype> printStatistics(QTextStream& output) const
    {
        qsizetype groupedPhotos = 0;
        qsizetype photosWithFaces = 0;
        QMap<qsizetype, qsizetype> photosByFaceCount;
        QList<qsizetype> faceGroups;
        QList<qsizetype> changedGroups;
        for (qsizetype row = 0; row < m_analysis.groups.size(); ++row) {
            const QList<qsizetype>& indexes = m_analysis.groups[row].photoIndexes;
            for (const qsizetype photoIndex : indexes) {
                const std::optional<FaceAnalysis>& faces = m_analysis.photos[photoIndex].faces;
                ++groupedPhotos;
                photosWithFaces += faces && !faces->faces.isEmpty();
                ++photosByFaceCount[faces ? faces->faces.size() : -1];
            }
            if (!BestPhotoPicker::comparesFaces(m_analysis.photos, indexes))
                continue;
            faceGroups.append(row);
            if (BestPhotoPicker::bestPhoto(m_analysis.photos, indexes) != wholeFrameBest(indexes))
                changedGroups.append(row);
        }
        output << photosWithFaces << " of " << groupedPhotos << " grouped photos show a main face; photos by face count:";
        for (auto entry = photosByFaceCount.cbegin(); entry != photosByFaceCount.cend(); ++entry)
            output << " " << (entry.key() < 0 ? QString("unanalyzed") : QString::number(entry.key())) << ":" << entry.value();
        output << "\n" << faceGroups.size() << " of " << m_analysis.groups.size() << " groups compared on faces, "
               << changedGroups.size() << " with a different suggestion than the whole frame\n";
        return changedGroups;
    }

    void writeSheet(const QString& outputPath, const QList<qsizetype>& groupRows, QTextStream& output) const
    {
        const QSize cellSize(400, 160);
        const int labelHeight = 24;
        const int maximumColumns = 6;
        QImage sheet(maximumColumns * cellSize.width(), groupRows.size() * (cellSize.height() + labelHeight),
                     QImage::Format_RGB32);
        sheet.fill(Qt::black);
        QPainter painter(&sheet);
        painter.setFont(QFont("Arial", 12, QFont::Bold));
        for (qsizetype row = 0; row < groupRows.size(); ++row) {
            const QList<qsizetype>& indexes = m_analysis.groups[groupRows[row]].photoIndexes;
            const std::optional<qsizetype> faceBest = BestPhotoPicker::bestPhoto(m_analysis.photos, indexes);
            const QSet<qsizetype> closedEyes = BlinkFinder::photosWithClosedEyes(m_analysis.photos, indexes, flagging);
            const std::optional<qsizetype> frameBest = wholeFrameBest(indexes);
            const QList<qsizetype> shown = indexes.mid(0, maximumColumns);
            const QList<QImage> bands = QtConcurrent::blockingMapped(
                shown, [this, &cellSize](qsizetype photoIndex) { return largestEyeBand(photoIndex, cellSize); });
            output << "#" << groupRows[row] + 1 << ":";
            for (qsizetype column = 0; column < shown.size(); ++column) {
                const PhotoRecord& photo = m_analysis.photos[shown[column]];
                const QPoint origin(column * cellSize.width(), row * (cellSize.height() + labelHeight));
                painter.drawImage(origin + QPoint(0, labelHeight), bands[column]);
                const QString label = QString("#%1.%2 face %3%4 / frame %5%6 eyes %7%8")
                                          .arg(groupRows[row] + 1)
                                          .arg(column + 1)
                                          .arg(photo.faces ? photo.faces->sharpness().value_or(0.0) : 0.0, 0, 'f', 0)
                                          .arg(shown[column] == faceBest ? " ★" : "")
                                          .arg(*photo.sharpness, 0, 'f', 0)
                                          .arg(shown[column] == frameBest ? " *" : "")
                                          .arg(lowestOpenness(photo.faces.value_or(FaceAnalysis())), 0, 'f', 2)
                                          .arg(closedEyes.contains(shown[column]) ? " CLOSED" : "");
                painter.setPen(shown[column] == faceBest ? Qt::yellow : Qt::white);
                painter.drawText(QRect(origin + QPoint(6, 0), QSize(cellSize.width(), labelHeight)), Qt::AlignVCenter, label);
                output << " " << qRound(photo.faces ? photo.faces->sharpness().value_or(0.0) : 0.0) << "/" << qRound(*photo.sharpness);
            }
            output << "\n";
        }
        painter.end();
        sheet.save(outputPath);
    }

    void writeEyesSheet(const QString& outputPath, const QString& measure, QTextStream& output) const
    {
        // The 36 first faces in the order of the measure, then a sample across the whole range.
        QList<std::pair<qsizetype, FaceRegion>> faces;
        for (const PhotoGroup& group : m_analysis.groups) {
            for (const qsizetype photoIndex : group.photoIndexes) {
                if (m_analysis.photos[photoIndex].faces) {
                    for (const FaceRegion& face : m_analysis.photos[photoIndex].faces->faces)
                        faces.append({photoIndex, face});
                }
            }
        }
        const auto value = [&measure](const FaceRegion& face) {
            // Tint sorts from the most tinted, the other measures from the lowest.
            return measure == "tint" ? -face.eyeTint : measure == "brightness" ? face.eyeBrightness : face.eyeOpenness;
        };
        std::sort(faces.begin(), faces.end(), [&value](const auto& first, const auto& second) {
            return value(first.second) < value(second.second);
        });
        output << faces.size() << " faces; " << measure << " by decile:";
        for (int decile = 0; decile <= 10 && !faces.isEmpty(); ++decile)
            output << " " << QString::number(std::abs(value(faces[std::min(faces.size() - 1, faces.size() * decile / 10)].second)), 'f', 3);
        output << "\n";

        QList<std::pair<qsizetype, FaceRegion>> shown = faces.mid(0, 36);
        for (int sample = 1; sample <= 24 && faces.size() > 36; ++sample)
            shown.append(faces[36 + (faces.size() - 37) * sample / 24]);
        const QSize cellSize(330, 132);
        const int labelHeight = 22;
        const int columns = 6;
        const int rows = int((shown.size() + columns - 1) / columns);
        QImage sheet(columns * cellSize.width(), rows * (cellSize.height() + labelHeight), QImage::Format_RGB32);
        sheet.fill(Qt::black);
        const QList<QImage> bands = QtConcurrent::blockingMapped(shown, [this, &cellSize](const auto& entry) {
            return approximateEyeBand(entry.first, entry.second.box, cellSize);
        });
        QPainter painter(&sheet);
        painter.setFont(QFont("Arial", 11, QFont::Bold));
        for (qsizetype index = 0; index < shown.size(); ++index) {
            const QPoint origin(int(index % columns) * cellSize.width(), int(index / columns) * (cellSize.height() + labelHeight));
            painter.drawImage(origin + QPoint(0, labelHeight), bands[index]);
            painter.setPen(index < 36 ? Qt::yellow : Qt::white);
            painter.drawText(QRect(origin + QPoint(6, 0), QSize(cellSize.width(), labelHeight)), Qt::AlignVCenter,
                             QString("b %1 t %2 o %3 %4").arg(shown[index].second.eyeBrightness, 0, 'f', 2)
                                 .arg(shown[index].second.eyeTint, 0, 'f', 3)
                                 .arg(shown[index].second.eyeOpenness, 0, 'f', 2)
                                 .arg(m_analysis.photos[shown[index].first].fileName()));
        }
        painter.end();
        sheet.save(outputPath);
    }

    QList<qsizetype> blinkGroups(QTextStream& output) const
    {
        QList<qsizetype> rows;
        qsizetype closedPhotos = 0;
        for (qsizetype row = 0; row < m_analysis.groups.size(); ++row) {
            const qsizetype closed
                = BlinkFinder::photosWithClosedEyes(m_analysis.photos, m_analysis.groups[row].photoIndexes, flagging).size();
            closedPhotos += closed;
            if (closed > 0)
                rows.append(row);
        }
        output << rows.size() << " groups with closed eyes, " << closedPhotos << " photos\n";
        return rows;
    }

private:
    static constexpr FaceParameters flagging{.flagsClosedEyes = true};

    const FolderAnalysis& m_analysis;

    static double lowestOpenness(const FaceAnalysis& analysis)
    {
        double lowest = 1.0;
        for (const FaceRegion& face : analysis.faces)
            lowest = std::min(lowest, face.eyeOpenness);
        return lowest;
    }

    QImage approximateEyeBand(qsizetype photoIndex, const QRectF& box, const QSize& cellSize) const
    {
        const QRectF band(box.x(), box.y() + box.height() * 0.2, box.width(), box.height() * 0.4);
        const QImage image = PhotoImageLoader().decodeRegion(m_analysis.photos[photoIndex].file.path, band);
        return image.scaled(cellSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    std::optional<qsizetype> wholeFrameBest(const QList<qsizetype>& indexes) const
    {
        QList<PhotoRecord> wholeFrames;
        for (const qsizetype photoIndex : indexes) {
            PhotoRecord photo = m_analysis.photos[photoIndex];
            photo.faces.reset();
            wholeFrames.append(photo);
        }
        QList<qsizetype> positions(indexes.size());
        std::iota(positions.begin(), positions.end(), 0);
        const std::optional<qsizetype> best = BestPhotoPicker::bestPhoto(wholeFrames, positions);
        return best ? std::optional<qsizetype>(indexes[*best]) : std::nullopt;
    }

    QImage largestEyeBand(qsizetype photoIndex, const QSize& cellSize) const
    {
        // The eyes of the leftmost stored face, at the width of a cell.
        const std::optional<FaceAnalysis>& analysis = m_analysis.photos[photoIndex].faces;
        if (!analysis || analysis->faces.isEmpty())
            return {};
        return approximateEyeBand(photoIndex, analysis->faces.first().box, cellSize);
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
    const QCommandLineOption sheetMeasureOption("sheet-measure", "Measure picked by --distances: shape or color.",
                                                "measure", "shape");
    const QCommandLineOption gapOption("gap", "Time gap range of studied pairs, in milliseconds.", "minimum,maximum",
                                       "0,3000");
    const QCommandLineOption sharpnessOption("sharpness-sheet", "Write a sharpness contact sheet of groups to <file>.", "file");
    const QCommandLineOption sharpnessGroupsOption("sharpness-groups", "Group numbers shown in the sharpness sheet.", "list",
                                                   "11,40,62,120,200,300,450,600");
    const QCommandLineOption facesOption("faces-sheet", "Write the eye bands of groups whose face suggestion differs to <file>.", "file");
    const QCommandLineOption eyesOption("eyes-sheet", "Write the eyes of the faces of grouped photos, ordered by --eyes-sort, to <file>.", "file");
    const QCommandLineOption eyesSortOption("eyes-sort", "Order of the eyes sheet: openness, brightness or tint.", "measure",
                                            "openness");
    const QCommandLineOption blinksOption("blinks-sheet", "Write the eye bands of groups with closed eyes to <file>.", "file");
    const QCommandLineOption facesGroupsOption("faces-groups", "Most groups shown in the faces sheet.", "count", "12");
    const QCommandLineOption labelFacesOption("label-faces", "Write face sheets and a labels file to fill in to <directory>.",
                                              "directory");
    const QCommandLineOption labelCountOption("label-count", "Most faces written by --label-faces.", "count", "200");
    const QCommandLineOption evaluateFacesOption("evaluate-faces", "Compare the eye rules with the labels of <file>.", "file");
    parser.addOptions({sheetOption, distancesOption, sheetMeasureOption, gapOption, sharpnessOption, sharpnessGroupsOption,
                       facesOption, facesGroupsOption, eyesOption, eyesSortOption, blinksOption, labelFacesOption,
                       labelCountOption, evaluateFacesOption});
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
    if (parser.isSet(labelFacesOption)) {
        FaceLabelStudy(analysis).writeLabelSet(parser.value(labelFacesOption), parser.value(labelCountOption).toInt(), output);
        return 0;
    }
    if (parser.isSet(evaluateFacesOption)) {
        FaceLabelStudy(analysis).evaluate(parser.value(evaluateFacesOption), output);
        return 0;
    }
    if (parser.isSet(blinksOption)) {
        const FaceStudy faces(analysis);
        faces.writeSheet(parser.value(blinksOption), faces.blinkGroups(output).mid(0, parser.value(facesGroupsOption).toInt()), output);
        return 0;
    }
    if (parser.isSet(eyesOption)) {
        FaceStudy(analysis).writeEyesSheet(parser.value(eyesOption), parser.value(eyesSortOption), output);
        return 0;
    }
    if (parser.isSet(facesOption)) {
        const FaceStudy faces(analysis);
        faces.measureTiming(output);
        const QList<qsizetype> changedGroups = faces.printStatistics(output);
        faces.writeSheet(parser.value(facesOption), changedGroups.mid(0, parser.value(facesGroupsOption).toInt()), output);
        return 0;
    }
    if (parser.isSet(sharpnessOption)) {
        const SharpnessStudy sharpness(analysis);
        sharpness.measureTiming(output);
        QList<int> groupRows;
        if (parser.value(sharpnessGroupsOption) == "auto")
            groupRows = sharpness.mostContrastedGroups(8, output);
        for (const QString& row : parser.value(sharpnessGroupsOption).split(','))
            if (row != "auto")
                groupRows.append(row.toInt());
        sharpness.writeSheet(parser.value(sharpnessOption), groupRows, output);
        return 0;
    }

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
        study.writeContactSheet(parser.value(sheetOption), distances, parser.value(sheetMeasureOption) == "color");
    }
    return 0;
}
