#include "FaceLabelStudy.h"

#include "comparison/BlinkFinder.h"
#include "loading/PhotoImageLoader.h"

#include <QDir>
#include <QFile>
#include <QLineF>
#include <QPainter>
#include <QRandomGenerator>
#include <QTextStream>
#include <QtConcurrent>

#include <algorithm>

FaceLabelStudy::FaceLabelStudy(const FolderAnalysis& analysis)
    : m_analysis(analysis)
{
    for (qsizetype photoIndex = 0; photoIndex < analysis.photos.size(); ++photoIndex)
        m_photoByFileName.insert(analysis.photos[photoIndex].fileName(), photoIndex);
}

void FaceLabelStudy::writeLabelSet(const QString& directoryPath, qsizetype faceBudget, QTextStream& output) const
{
    QDir().mkpath(directoryPath);
    const QList<SelectedFace> faces = facesOf(selectGroups(faceBudget, output));
    writeLabelFile(QDir(directoryPath).filePath("labels.tsv"), faces);
    writeSheets(directoryPath, faces, output);
    output << faces.size() << " faces to label in " << QDir::toNativeSeparators(directoryPath) << "\n";
}

QList<qsizetype> FaceLabelStudy::selectGroups(qsizetype faceBudget, QTextStream& output) const
{
    // Groups where the current rules flag closed eyes come first, then groups with hidden eyes, then random
    // groups, which measure what the rules miss. Whole groups are kept so the labels can be compared within
    // a group.
    QList<qsizetype> flagged;
    QList<qsizetype> hidden;
    QList<qsizetype> others;
    for (qsizetype row = 0; row < m_analysis.groups.size(); ++row) {
        const qsizetype count = faceCount(row);
        if (count == 0 || count > faceBudget / 4)
            continue;
        (hasFlaggedFace(row) ? flagged : hasHiddenFace(row) ? hidden : others).append(row);
    }
    QList<qsizetype> selected;
    qsizetype faceTotal = 0;
    takeGroups(flagged, faceBudget / 2, selected, faceTotal);
    output << selected.size() << " of " << flagged.size() << " groups with closed eyes flagged, ";
    const qsizetype flaggedCount = selected.size();
    takeGroups(hidden, faceBudget * 2 / 3, selected, faceTotal);
    output << selected.size() - flaggedCount << " of " << hidden.size() << " groups with hidden eyes, ";
    const qsizetype notableCount = selected.size();
    takeGroups(others, faceBudget, selected, faceTotal);
    output << selected.size() - notableCount << " of " << others.size() << " other groups with faces\n";
    std::sort(selected.begin(), selected.end());
    return selected;
}

void FaceLabelStudy::takeGroups(QList<qsizetype> candidates, qsizetype faceBudget, QList<qsizetype>& selected,
                                qsizetype& faceTotal) const
{
    QRandomGenerator generator(randomSeed);
    std::shuffle(candidates.begin(), candidates.end(), generator);
    for (const qsizetype row : candidates) {
        if (faceTotal + faceCount(row) > faceBudget)
            continue;
        selected.append(row);
        faceTotal += faceCount(row);
    }
}

qsizetype FaceLabelStudy::faceCount(qsizetype groupRow) const
{
    qsizetype count = 0;
    for (const qsizetype photoIndex : m_analysis.groups[groupRow].photoIndexes) {
        if (m_analysis.photos[photoIndex].faces)
            count += m_analysis.photos[photoIndex].faces->faces.size();
    }
    return count;
}

bool FaceLabelStudy::hasFlaggedFace(qsizetype groupRow) const
{
    return !BlinkFinder::photosWithClosedEyes(m_analysis.photos, m_analysis.groups[groupRow].photoIndexes, flagging).isEmpty();
}

bool FaceLabelStudy::hasHiddenFace(qsizetype groupRow) const
{
    const QList<qsizetype>& indexes = m_analysis.groups[groupRow].photoIndexes;
    return std::any_of(indexes.cbegin(), indexes.cend(), [this](qsizetype photoIndex) {
        const std::optional<FaceAnalysis>& faces = m_analysis.photos[photoIndex].faces;
        return faces && std::any_of(faces->faces.cbegin(), faces->faces.cend(),
                                    [](const FaceRegion& face) { return !BlinkFinder::areEyesVisible(face); });
    });
}

QList<FaceLabelStudy::SelectedFace> FaceLabelStudy::facesOf(const QList<qsizetype>& groupRows) const
{
    QList<SelectedFace> faces;
    for (const qsizetype row : groupRows) {
        const QList<qsizetype>& indexes = m_analysis.groups[row].photoIndexes;
        for (qsizetype position = 0; position < indexes.size(); ++position) {
            const std::optional<FaceAnalysis>& analysis = m_analysis.photos[indexes[position]].faces;
            for (const FaceRegion& face : analysis.value_or(FaceAnalysis()).faces)
                faces.append(SelectedFace{row, position, indexes[position], face});
        }
    }
    return faces;
}

void FaceLabelStudy::writeLabelFile(const QString& path, const QList<SelectedFace>& faces) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    QTextStream stream(&file);
    stream << "# Face labels of " << QDir::toNativeSeparators(m_analysis.folderPath) << "\n"
           << "# Replace each ? with one label, or its first letter:\n"
           << "#   open    eyes open\n"
           << "#   narrow  eyes partly open: squint, smile, looking down\n"
           << "#   closed  eyes closed or almost: a blink\n"
           << "#   hidden  eyes not visible: sunglasses, reflections, hair, hand, head turned away\n"
           << "#   skip    not a face, or too small or blurred to tell\n"
           << "# id\tlabel\tfile\tcenter x\tcenter y\twidth\n";
    for (qsizetype index = 0; index < faces.size(); ++index) {
        const SelectedFace& selected = faces[index];
        stream << index + 1 << "\t?\t" << m_analysis.photos[selected.photoIndex].fileName() << "\t"
               << QString::number(selected.face.box.center().x(), 'f', 5) << "\t"
               << QString::number(selected.face.box.center().y(), 'f', 5) << "\t"
               << QString::number(selected.face.box.width(), 'f', 5) << "\n";
    }
}

void FaceLabelStudy::writeSheets(const QString& directoryPath, const QList<SelectedFace>& faces, QTextStream& output) const
{
    QList<int> ids(faces.size());
    std::iota(ids.begin(), ids.end(), 1);
    const QList<QImage> tiles = QtConcurrent::blockingMapped(
        ids, [this, &faces](int id) { return tile(faces[id - 1], id); });
    const QList<QList<qsizetype>> rows = sheetRows(faces);
    const int tileHeight = captionHeight + faceHeight + eyesHeight;
    for (qsizetype first = 0; first < rows.size(); first += rowsPerSheet) {
        const qsizetype rowCount = std::min<qsizetype>(rowsPerSheet, rows.size() - first);
        QImage sheet(columns * tileWidth, int(rowCount) * tileHeight, QImage::Format_RGB32);
        sheet.fill(Qt::black);
        QPainter painter(&sheet);
        for (qsizetype row = 0; row < rowCount; ++row) {
            for (qsizetype column = 0; column < rows[first + row].size(); ++column)
                painter.drawImage(QPoint(int(column) * tileWidth, int(row) * tileHeight), tiles[rows[first + row][column]]);
        }
        painter.end();
        const QString name = QString("faces-%1.png").arg(first / rowsPerSheet + 1, 2, 10, QChar('0'));
        sheet.save(QDir(directoryPath).filePath(name));
        output << name << ": faces " << rows[first].first() + 1 << "–" << rows[first + rowCount - 1].last() + 1 << "\n";
    }
}

QList<QList<qsizetype>> FaceLabelStudy::sheetRows(const QList<SelectedFace>& faces) const
{
    // Each group starts a new row, so the faces of a person in one burst are side by side.
    QList<QList<qsizetype>> rows;
    for (qsizetype index = 0; index < faces.size(); ++index) {
        const bool startsGroup = index == 0 || faces[index].groupRow != faces[index - 1].groupRow;
        if (startsGroup || rows.last().size() == columns)
            rows.append(QList<qsizetype>());
        rows.last().append(index);
    }
    return rows;
}

QImage FaceLabelStudy::tile(const SelectedFace& selected, int id) const
{
    const PhotoRecord& photo = m_analysis.photos[selected.photoIndex];
    const QRectF& box = selected.face.box;
    const QRectF eyes(box.x(), box.y() + box.height() * 0.2, box.width(), box.height() * 0.4);
    const QImage face = PhotoImageLoader().decodeRegion(photo.file.path, squareAround(box, photo.orientedPixelSize()))
                            .scaled(tileWidth, faceHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QImage eyeBand = PhotoImageLoader().decodeRegion(photo.file.path, eyes)
                               .scaled(tileWidth, eyesHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QImage result(tileWidth, captionHeight + faceHeight + eyesHeight, QImage::Format_RGB32);
    result.fill(QColor(32, 32, 32));
    QPainter painter(&result);
    painter.drawImage(QPoint((tileWidth - face.width()) / 2, captionHeight + (faceHeight - face.height()) / 2), face);
    painter.drawImage(QPoint((tileWidth - eyeBand.width()) / 2, captionHeight + faceHeight), eyeBand);
    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", 13, QFont::Bold));
    painter.drawText(QRect(8, 0, tileWidth - 16, captionHeight), Qt::AlignVCenter | Qt::AlignLeft, QString::number(id));
    painter.setPen(QColor(170, 170, 170));
    painter.setFont(QFont("Arial", 10));
    painter.drawText(QRect(8, 0, tileWidth - 16, captionHeight), Qt::AlignVCenter | Qt::AlignRight,
                     QString("#%1.%2").arg(selected.groupRow + 1).arg(selected.position + 1));
    painter.setPen(QColor(90, 90, 90));
    painter.drawRect(result.rect().adjusted(0, 0, -1, -1));
    return result;
}

QRectF FaceLabelStudy::squareAround(const QRectF& box, const QSize& pixelSize)
{
    if (pixelSize.isEmpty())
        return box;
    const double side = std::max(box.width() * pixelSize.width(), box.height() * pixelSize.height()) * tileSidePerFaceSide;
    QRectF square(0, 0, side / pixelSize.width(), side / pixelSize.height());
    square.moveCenter(box.center());
    return square;
}

void FaceLabelStudy::evaluate(const QString& labelsPath, QTextStream& output) const
{
    const QList<EvaluatedFace> faces = match(readLabels(labelsPath, output));
    printLabelCounts(faces, output);
    printClosedEyes(faces, output);
    printHiddenEyes(faces, output);
    printOpennessByLabel(faces, output);
    printOpeningSweep(faces, output);
}

QList<FaceLabelStudy::LabeledFace> FaceLabelStudy::readLabels(const QString& path, QTextStream& output) const
{
    QList<LabeledFace> faces;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        output << "Cannot read " << QDir::toNativeSeparators(path) << "\n";
        return faces;
    }
    QTextStream stream(&file);
    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        if (line.trimmed().isEmpty() || line.startsWith('#'))
            continue;
        const QStringList fields = line.split('\t');
        const QString label = normalizedLabel(fields.value(1));
        if (fields.size() < 6 || label.isEmpty()) {
            output << "Ignored line: " << line << "\n";
            continue;
        }
        faces.append(LabeledFace{fields[0].toInt(), label, fields[2], QPointF(fields[3].toDouble(), fields[4].toDouble()),
                                 fields[5].toDouble()});
    }
    return faces;
}

QString FaceLabelStudy::normalizedLabel(const QString& text)
{
    const QString lowered = text.trimmed().toLower();
    if (lowered == "?")
        return lowered;
    for (const QString& label : labels) {
        if (lowered == label || lowered == label.first(1))
            return label;
    }
    return {};
}

QList<FaceLabelStudy::EvaluatedFace> FaceLabelStudy::match(const QList<LabeledFace>& labeled) const
{
    QList<EvaluatedFace> faces;
    for (const LabeledFace& face : labeled) {
        const auto photo = m_photoByFileName.constFind(face.fileName);
        faces.append(EvaluatedFace{face, photo != m_photoByFileName.cend() ? nearestFace(face, *photo) : std::nullopt});
    }
    return faces;
}

std::optional<FaceRegion> FaceLabelStudy::nearestFace(const LabeledFace& labeled, qsizetype photoIndex) const
{
    // Faces are found again by position, so the labels outlive a change of detector or of face order.
    const std::optional<FaceAnalysis>& analysis = m_analysis.photos[photoIndex].faces;
    std::optional<FaceRegion> nearest;
    double nearestDistance = labeled.width * maximumMatchDistancePerFaceWidth;
    for (const FaceRegion& face : analysis.value_or(FaceAnalysis()).faces) {
        const double distance = QLineF(labeled.center, face.box.center()).length();
        if (distance <= nearestDistance) {
            nearest = face;
            nearestDistance = distance;
        }
    }
    return nearest;
}

bool FaceLabelStudy::isFlagged(const EvaluatedFace& evaluated, const FaceParameters& parameters) const
{
    return evaluated.face && BlinkFinder::hasClosedEyes(*evaluated.face, parameters);
}

void FaceLabelStudy::printLabelCounts(const QList<EvaluatedFace>& faces, QTextStream& output) const
{
    QStringList counted = labels;
    counted.append("?");
    output << faces.size() << " labeled faces:";
    for (const QString& label : counted) {
        output << " " << label << " " << std::count_if(faces.cbegin(), faces.cend(), [&label](const EvaluatedFace& face) {
            return face.labeled.label == label;
        });
    }
    output << "\nNo longer found (not detected, or photo not grouped):";
    for (const EvaluatedFace& face : faces) {
        if (!face.face && face.labeled.label != "skip")
            output << " " << face.labeled.id << " (" << face.labeled.label << ")";
    }
    output << "\n";
}

void FaceLabelStudy::printClosedEyes(const QList<EvaluatedFace>& faces, QTextStream& output) const
{
    const FaceParameters parameters;
    output << "Closed eyes, opening below " << parameters.closedEyesOpeningPercent << " %:\n  flagged by label:";
    for (const QString& label : labels.mid(0, 4)) {
        qsizetype total = 0;
        qsizetype flagged = 0;
        for (const EvaluatedFace& face : faces) {
            total += face.labeled.label == label;
            flagged += face.labeled.label == label && isFlagged(face, parameters);
        }
        output << " " << label << " " << flagged << "/" << total;
    }
    output << "\n  missed closed eyes:";
    for (const EvaluatedFace& face : faces) {
        if (face.labeled.label == "closed" && !isFlagged(face, parameters))
            output << " " << face.labeled.id;
    }
    output << "\n  wrongly flagged:";
    for (const EvaluatedFace& face : faces) {
        if (face.labeled.label != "closed" && face.labeled.label != "?" && isFlagged(face, parameters))
            output << " " << face.labeled.id << " (" << face.labeled.label << ")";
    }
    output << "\n";
}

void FaceLabelStudy::printHiddenEyes(const QList<EvaluatedFace>& faces, QTextStream& output) const
{
    qsizetype hidden = 0;
    qsizetype caught = 0;
    output << "Hidden eyes check:\n  taken as visible:";
    for (const EvaluatedFace& face : faces) {
        if (face.labeled.label != "hidden" || !face.face)
            continue;
        ++hidden;
        if (!BlinkFinder::areEyesVisible(*face.face))
            ++caught;
        else
            output << " " << face.labeled.id;
    }
    output << "\n  visible eyes taken as hidden:";
    for (const EvaluatedFace& face : faces) {
        const bool isVisible = face.labeled.label == "open" || face.labeled.label == "narrow" || face.labeled.label == "closed";
        if (isVisible && face.face && !BlinkFinder::areEyesVisible(*face.face))
            output << " " << face.labeled.id << " (" << face.labeled.label << ")";
    }
    output << "\n  " << caught << " of " << hidden << " hidden eyes caught\n";
}

void FaceLabelStudy::printOpennessByLabel(const QList<EvaluatedFace>& faces, QTextStream& output) const
{
    output << "Openness by label (minimum, quartiles, maximum):\n";
    for (const QString& label : labels.mid(0, 4)) {
        QList<double> values;
        for (const EvaluatedFace& face : faces) {
            if (face.labeled.label == label && face.face)
                values.append(face.face->eyeOpenness);
        }
        if (values.isEmpty())
            continue;
        std::sort(values.begin(), values.end());
        output << "  " << label << ":";
        for (const int quarter : {0, 1, 2, 3, 4})
            output << " " << QString::number(values[(values.size() - 1) * quarter / 4], 'f', 3);
        output << "\n";
    }
}

void FaceLabelStudy::printOpeningSweep(const QList<EvaluatedFace>& faces, QTextStream& output) const
{
    // Recall counts every closed eye labeled, including those no longer detected.
    const qsizetype closed = std::count_if(faces.cbegin(), faces.cend(),
                                           [](const EvaluatedFace& face) { return face.labeled.label == "closed"; });
    output << "Opening below: closed eyes caught (recall), flags that are closed eyes (precision), wrong flags\n";
    for (int opening = 6; opening <= 16; ++opening) {
        FaceParameters parameters;
        parameters.closedEyesOpeningPercent = opening;
        qsizetype flagged = 0;
        qsizetype correct = 0;
        QStringList wrong;
        for (const EvaluatedFace& face : faces) {
            if (face.labeled.label == "skip" || face.labeled.label == "?" || !isFlagged(face, parameters))
                continue;
            ++flagged;
            correct += face.labeled.label == "closed";
            if (face.labeled.label != "closed")
                wrong << QString("%1 (%2)").arg(face.labeled.id).arg(face.labeled.label);
        }
        output << "  " << opening << " %: recall " << percent(correct, closed) << " (" << correct << "/" << closed
               << "), precision " << percent(correct, flagged) << " (" << correct << "/" << flagged << ") "
               << wrong.join(' ') << "\n";
    }
}

QString FaceLabelStudy::percent(qsizetype part, qsizetype total)
{
    return total == 0 ? QString("-") : QString("%1 %").arg(qRound(100.0 * part / total));
}
