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
    static constexpr int inputSide = 192;
    static constexpr qsizetype landmarkCount = 468;

    FaceLandmarker();

    bool isValid() const;
    std::optional<FaceLandmarks> landmarks(const QImage& crop) const;

private:
    static constexpr auto modelPath = ":/faces/models/face_mesh_Nx3x192x192.onnx";

    InferenceSession m_session;

    QList<float> inputTensor(const QImage& crop) const;
};
