#include "faces/FaceLandmarker.h"

#include <cmath>

FaceLandmarker::FaceLandmarker()
    : m_session(modelPath)
{
}

bool FaceLandmarker::isValid() const
{
    return m_session.isValid();
}

std::optional<FaceLandmarks> FaceLandmarker::landmarks(const QImage& crop) const
{
    if (crop.size() != QSize(inputSide, inputSide) || !isValid())
        return std::nullopt;
    const QHash<QByteArray, QList<float>> outputs = m_session.run(inputTensor(crop), {1, 3, inputSide, inputSide});
    const QList<float> coordinates = outputs.value("landmarks");
    const QList<float> score = outputs.value("score");
    if (coordinates.size() != 3 * landmarkCount || score.size() != 1)
        return std::nullopt;

    // Points are in crop pixels; the score is a logit.
    FaceLandmarks result;
    result.presence = 1.0 / (1.0 + std::exp(-double(score.first())));
    for (qsizetype point = 0; point < landmarkCount; ++point)
        result.points.append(QPointF(coordinates[3 * point], coordinates[3 * point + 1]));
    return result;
}

QList<float> FaceLandmarker::inputTensor(const QImage& crop) const
{
    // Planar red, green, blue channels with values from 0 to 1.
    const QImage rgb = crop.convertToFormat(QImage::Format_RGB32);
    const qsizetype planeSize = qsizetype(inputSide) * inputSide;
    QList<float> tensor(3 * planeSize);
    for (int y = 0; y < inputSide; ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        for (int x = 0; x < inputSide; ++x) {
            const qsizetype offset = qsizetype(y) * inputSide + x;
            tensor[offset] = float(qRed(line[x])) / 255.0f;
            tensor[planeSize + offset] = float(qGreen(line[x])) / 255.0f;
            tensor[2 * planeSize + offset] = float(qBlue(line[x])) / 255.0f;
        }
    }
    return tensor;
}
