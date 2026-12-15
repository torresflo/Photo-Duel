#pragma once

#include "faces/InferenceSession.h"

#include <QImage>
#include <QPointF>

#include <optional>

struct FaceLandmarks
{
    QList<QPointF> points;
    double presence = 0.0;
};

class FaceLandmarker
{
public:
    static constexpr int inputSide = 256;
    static constexpr qsizetype landmarkCount = 478;

    FaceLandmarker();

    bool isValid() const;
    std::optional<FaceLandmarks> landmarks(const QImage& crop) const;

private:
    static constexpr auto modelPath = ":/faces/models/face_landmarker_Nx3x256x256.onnx";

    InferenceSession m_session;

    QList<float> inputTensor(const QImage& crop) const;
};
