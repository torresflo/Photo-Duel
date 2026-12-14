#include "faces/FaceAnalyzer.h"

#include "imaging/SharpnessEstimator.h"
#include "loading/PhotoImageLoader.h"

#include <QLineF>

#include <algorithm>

bool FaceAnalyzer::isValid() const
{
    return m_detector.isValid();
}

FaceAnalysis FaceAnalyzer::analyze(const QImage& image, const QString& filePath) const
{
    FaceAnalysis analysis;
    for (const DetectedFace& face : mainFaces(m_detector.detect(image)))
        analysis.faces.append(FaceRegion{face.box, eyeSharpness(filePath, eyeBand(face, image.size()))});
    return analysis;
}

QList<DetectedFace> FaceAnalyzer::mainFaces(QList<DetectedFace> faces) const
{
    // Faces much smaller than the largest one are bystanders, not the subject.
    faces.removeIf([](const DetectedFace& face) { return face.box.width() < minimumFaceWidth; });
    std::sort(faces.begin(), faces.end(), [](const DetectedFace& first, const DetectedFace& second) {
        return first.box.width() > second.box.width();
    });
    if (faces.size() > maximumFaceCount)
        faces.resize(maximumFaceCount);
    if (!faces.isEmpty()) {
        const double largestWidth = faces.first().box.width();
        faces.removeIf([largestWidth](const DetectedFace& face) { return face.box.width() < largestWidth * mainFaceWidthRatio; });
    }
    std::sort(faces.begin(), faces.end(), [](const DetectedFace& first, const DetectedFace& second) {
        return first.box.center().x() < second.box.center().x();
    });
    return faces;
}

QRectF FaceAnalyzer::eyeBand(const DetectedFace& face, const QSizeF& imageSize) const
{
    // Eye distance is measured in pixels; a face in profile falls back to a share of its width.
    const auto toPixels = [&imageSize](const QPointF& point) {
        return QPointF(point.x() * imageSize.width(), point.y() * imageSize.height());
    };
    const QPointF firstEye = toPixels(face.eyes[0]);
    const QPointF secondEye = toPixels(face.eyes[1]);
    const double eyeDistance = std::max(QLineF(firstEye, secondEye).length(),
                                        face.box.width() * imageSize.width() * minimumEyeDistancePerFaceWidth);
    QRectF band(0, 0, eyeDistance * eyeBandWidthPerEyeDistance, eyeDistance * eyeBandHeightPerEyeDistance);
    band.moveCenter((firstEye + secondEye) / 2);
    band = band.intersected(QRectF(QPointF(), imageSize));
    return QRectF(band.x() / imageSize.width(), band.y() / imageSize.height(), band.width() / imageSize.width(),
                  band.height() / imageSize.height());
}

double FaceAnalyzer::eyeSharpness(const QString& filePath, const QRectF& eyeBand) const
{
    // Every band is scaled to the same width, so the faces of one group are measured at the same scale.
    const QImage band = PhotoImageLoader().decodeRegion(filePath, eyeBand);
    if (band.isNull())
        return 0.0;
    return SharpnessEstimator().laplacianVariance(band.scaledToWidth(eyeBandWidth, Qt::SmoothTransformation));
}
