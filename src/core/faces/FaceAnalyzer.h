#pragma once

#include "faces/FaceAnalysis.h"
#include "faces/FaceDetector.h"

class FaceAnalyzer
{
public:
    static constexpr double minimumFaceWidth = 0.03;
    static constexpr double mainFaceWidthRatio = 0.5;
    static constexpr qsizetype maximumFaceCount = 5;
    static constexpr int eyeBandWidth = 256;

    bool isValid() const;
    FaceAnalysis analyze(const QImage& image, const QString& filePath) const;
    QList<DetectedFace> mainFaces(QList<DetectedFace> faces) const;
    QRectF eyeBand(const DetectedFace& face, const QSizeF& imageSize) const;

private:
    static constexpr double eyeBandWidthPerEyeDistance = 2.0;
    static constexpr double eyeBandHeightPerEyeDistance = 0.8;
    static constexpr double minimumEyeDistancePerFaceWidth = 0.3;

    FaceDetector m_detector;

    double eyeSharpness(const QString& filePath, const QRectF& eyeBand) const;
};
