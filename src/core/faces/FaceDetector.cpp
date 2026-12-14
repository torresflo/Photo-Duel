#include "faces/FaceDetector.h"

#include <algorithm>
#include <cmath>

FaceDetector::FaceDetector()
    : m_session(modelPath)
{
}

bool FaceDetector::isValid() const
{
    return m_session.isValid();
}

QList<DetectedFace> FaceDetector::detect(const QImage& image) const
{
    if (image.isNull() || !isValid())
        return {};
    // The model takes a fixed square: the image is scaled into its top left corner, the rest stays black.
    const QImage scaled = image.scaled(inputSide, inputSide, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_RGB32);
    const QHash<QByteArray, QList<float>> outputs = m_session.run(inputTensor(scaled), {1, 3, inputSide, inputSide});
    return withoutOverlaps(decode(outputs, scaled.size()));
}

QList<float> FaceDetector::inputTensor(const QImage& scaled) const
{
    // Planar blue, green, red channels with values from 0 to 255.
    const qsizetype planeSize = qsizetype(inputSide) * inputSide;
    QList<float> tensor(3 * planeSize, 0.0f);
    for (int y = 0; y < scaled.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(scaled.constScanLine(y));
        for (int x = 0; x < scaled.width(); ++x) {
            const qsizetype offset = qsizetype(y) * inputSide + x;
            tensor[offset] = float(qBlue(line[x]));
            tensor[planeSize + offset] = float(qGreen(line[x]));
            tensor[2 * planeSize + offset] = float(qRed(line[x]));
        }
    }
    return tensor;
}

QList<DetectedFace> FaceDetector::decode(const QHash<QByteArray, QList<float>>& outputs, const QSizeF& scaledSize) const
{
    QList<DetectedFace> faces;
    for (const int stride : strides)
        appendStrideFaces(faces, outputs, stride, scaledSize);
    return faces;
}

void FaceDetector::appendStrideFaces(QList<DetectedFace>& faces, const QHash<QByteArray, QList<float>>& outputs,
                                     int stride, const QSizeF& scaledSize) const
{
    const QByteArray suffix = "_" + QByteArray::number(stride);
    const QList<float> classScores = outputs.value("cls" + suffix);
    const QList<float> objectScores = outputs.value("obj" + suffix);
    const QList<float> boxes = outputs.value("bbox" + suffix);
    const QList<float> landmarks = outputs.value("kps" + suffix);
    const int columns = inputSide / stride;
    const qsizetype cellCount = qsizetype(columns) * columns;
    if (classScores.size() != cellCount || objectScores.size() != cellCount || boxes.size() != 4 * cellCount
        || landmarks.size() != landmarkValueCount * cellCount)
        return;

    // Each grid cell predicts offsets from its own position, in units of the stride.
    for (qsizetype cell = 0; cell < cellCount; ++cell) {
        const double confidence = std::sqrt(std::clamp(double(classScores[cell]), 0.0, 1.0)
                                            * std::clamp(double(objectScores[cell]), 0.0, 1.0));
        if (confidence < minimumConfidence)
            continue;
        const double column = double(cell % columns);
        const double row = double(cell / columns);
        const float* box = boxes.constData() + 4 * cell;
        const float* points = landmarks.constData() + landmarkValueCount * cell;
        const double width = std::exp(box[2]) * stride;
        const double height = std::exp(box[3]) * stride;
        const double left = (column + box[0]) * stride - width / 2;
        const double top = (row + box[1]) * stride - height / 2;

        DetectedFace face;
        face.confidence = confidence;
        face.box = QRectF(left / scaledSize.width(), top / scaledSize.height(), width / scaledSize.width(),
                          height / scaledSize.height());
        for (int eye = 0; eye < 2; ++eye)
            face.eyes[eye] = QPointF((column + points[2 * eye]) * stride / scaledSize.width(),
                                     (row + points[2 * eye + 1]) * stride / scaledSize.height());
        faces.append(face);
    }
}

QList<DetectedFace> FaceDetector::withoutOverlaps(QList<DetectedFace> faces) const
{
    std::sort(faces.begin(), faces.end(), [](const DetectedFace& first, const DetectedFace& second) {
        return first.confidence > second.confidence;
    });
    QList<DetectedFace> kept;
    for (const DetectedFace& face : faces) {
        const bool overlapsKept = std::any_of(kept.cbegin(), kept.cend(), [&face](const DetectedFace& other) {
            return overlap(face.box, other.box) > maximumOverlap;
        });
        if (!overlapsKept)
            kept.append(face);
    }
    return kept;
}

double FaceDetector::overlap(const QRectF& first, const QRectF& second)
{
    const QRectF intersection = first.intersected(second);
    const double intersectionArea = intersection.width() * intersection.height();
    const double unionArea = first.width() * first.height() + second.width() * second.height() - intersectionArea;
    return unionArea > 0.0 ? intersectionArea / unionArea : 0.0;
}
