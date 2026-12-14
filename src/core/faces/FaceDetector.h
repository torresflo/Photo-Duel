#pragma once

#include "faces/InferenceSession.h"

#include <QImage>
#include <QPointF>
#include <QRectF>

#include <array>

struct DetectedFace
{
    QRectF box;
    std::array<QPointF, 2> eyes;
    double confidence = 0.0;
};

class FaceDetector
{
public:
    static constexpr int inputSide = 640;

    FaceDetector();

    bool isValid() const;
    QList<DetectedFace> detect(const QImage& image) const;

private:
    static constexpr auto modelPath = ":/faces/models/face_detection_yunet_2023mar.onnx";
    static constexpr std::array<int, 3> strides{8, 16, 32};
    static constexpr int landmarkValueCount = 10;
    static constexpr double minimumConfidence = 0.8;
    static constexpr double maximumOverlap = 0.3;

    InferenceSession m_session;

    QList<float> inputTensor(const QImage& scaled) const;
    QList<DetectedFace> decode(const QHash<QByteArray, QList<float>>& outputs, const QSizeF& scaledSize) const;
    void appendStrideFaces(QList<DetectedFace>& faces, const QHash<QByteArray, QList<float>>& outputs, int stride,
                           const QSizeF& scaledSize) const;
    QList<DetectedFace> withoutOverlaps(QList<DetectedFace> faces) const;
    static double overlap(const QRectF& first, const QRectF& second);
};
