#pragma once

#include "faces/FaceAnalysis.h"
#include "faces/FaceDetector.h"
#include "faces/FaceLandmarker.h"

#include <array>
#include <optional>

class FaceAnalyzer
{
public:
    static constexpr double minimumFaceWidth = 0.03;
    static constexpr double mainFaceWidthRatio = 0.5;
    static constexpr qsizetype maximumFaceCount = 5;
    static constexpr int eyeBandWidth = 256;
    static constexpr double minimumPresence = 0.5;

    bool isValid() const;
    FaceAnalysis analyze(const QImage& image, const QString& filePath) const;
    QList<DetectedFace> mainFaces(QList<DetectedFace> faces) const;
    QRectF eyeBand(const DetectedFace& face, const QSizeF& imageSize) const;
    QRectF meshArea(const DetectedFace& face, const QSizeF& imageSize) const;
    static double eyeOpenness(const QList<QPointF>& landmarks);
    static std::pair<double, double> eyeBrightnessAndTint(const QImage& meshInput, const QList<QPointF>& landmarks);

private:
    struct DecodedArea
    {
        QRectF normalizedRect;
        QImage image;
    };

    static constexpr double eyeBandWidthPerEyeDistance = 2.0;
    static constexpr double eyeBandHeightPerEyeDistance = 0.8;
    static constexpr double minimumEyeDistancePerFaceWidth = 0.3;
    static constexpr double meshSidePerFaceSide = 1.5;
    // Mesh indexes of each eye: outer corner, two upper lid points, inner corner, two lower lid points.
    static constexpr std::array<int, 6> rightEye{33, 160, 158, 133, 153, 144};
    static constexpr std::array<int, 6> leftEye{362, 385, 387, 263, 373, 380};
    static constexpr std::array<int, 2> cheeks{50, 280};
    static constexpr double eyeAreaHeightPerWidth = 0.6;
    static constexpr double cheekAreaSidePerEyeWidth = 0.5;

    FaceDetector m_detector;
    FaceLandmarker m_landmarker;

    std::optional<FaceRegion> analyzeFace(const DetectedFace& face, const QSizeF& imageSize, const QString& filePath) const;
    QImage meshInput(const DecodedArea& area, const DetectedFace& face, const QSizeF& imageSize) const;
    double eyeSharpness(const DecodedArea& area, const QRectF& eyeBand) const;
    static QPointF toPixels(const QPointF& normalized, const QSizeF& size);
    static QPointF toAreaPixels(const DecodedArea& area, const QPointF& normalized);
    static QRectF toAreaPixels(const DecodedArea& area, const QRectF& normalized);
    static double meshSide(const DetectedFace& face, const QSizeF& imageSize);
    static double eyeLineDegrees(const DetectedFace& face, const QSizeF& imageSize);
    static double eyeAspectRatio(const QList<QPointF>& landmarks, const std::array<int, 6>& eye);
    static QRectF eyeArea(const QList<QPointF>& landmarks, const std::array<int, 6>& eye);
    static std::array<double, 3> averageColor(const QImage& image, const QList<QRectF>& areas);
};
