#include "faces/FaceAnalyzer.h"

#include "imaging/SharpnessEstimator.h"
#include "loading/PhotoImageLoader.h"

#include <QLineF>
#include <QPainter>

#include <algorithm>
#include <cmath>

bool FaceAnalyzer::isValid() const
{
    return m_detector.isValid() && m_landmarker.isValid();
}

FaceAnalysis FaceAnalyzer::analyze(const QImage& image, const QString& filePath) const
{
    FaceAnalysis analysis;
    for (const DetectedFace& face : mainFaces(m_detector.detect(image))) {
        if (const std::optional<FaceRegion> region = analyzeFace(face, image.size(), filePath))
            analysis.faces.append(*region);
    }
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
    const QPointF firstEye = toPixels(face.eyes[0], imageSize);
    const QPointF secondEye = toPixels(face.eyes[1], imageSize);
    const double eyeDistance = std::max(QLineF(firstEye, secondEye).length(),
                                        face.box.width() * imageSize.width() * minimumEyeDistancePerFaceWidth);
    QRectF band(0, 0, eyeDistance * eyeBandWidthPerEyeDistance, eyeDistance * eyeBandHeightPerEyeDistance);
    band.moveCenter((firstEye + secondEye) / 2);
    band = band.intersected(QRectF(QPointF(), imageSize));
    return QRectF(band.x() / imageSize.width(), band.y() / imageSize.height(), band.width() / imageSize.width(),
                  band.height() / imageSize.height());
}

QRectF FaceAnalyzer::meshArea(const DetectedFace& face, const QSizeF& imageSize) const
{
    // The bounding box of the mesh's square, which is turned to level the eyes.
    const double radians = qDegreesToRadians(eyeLineDegrees(face, imageSize));
    const double side = meshSide(face, imageSize) * (std::abs(std::cos(radians)) + std::abs(std::sin(radians)));
    QRectF area(0, 0, side, side);
    area.moveCenter(toPixels(face.box.center(), imageSize));
    area = area.intersected(QRectF(QPointF(), imageSize));
    return QRectF(area.x() / imageSize.width(), area.y() / imageSize.height(), area.width() / imageSize.width(),
                  area.height() / imageSize.height());
}

double FaceAnalyzer::eyeOpenness(const QList<QPointF>& landmarks)
{
    if (landmarks.size() < FaceLandmarker::landmarkCount)
        return 0.0;
    return (eyeAspectRatio(landmarks, rightEye) + eyeAspectRatio(landmarks, leftEye)) / 2.0;
}

std::pair<double, double> FaceAnalyzer::eyeBrightnessAndTint(const QImage& meshInput, const QList<QPointF>& landmarks)
{
    // Compared with the cheeks: sunglasses make the eyes much darker, or of another hue when mirrored;
    // bare eyes, open or closed, keep the tones of the skin around them.
    if (landmarks.size() < FaceLandmarker::landmarkCount)
        return {1.0, 0.0};
    const QRectF right = eyeArea(landmarks, rightEye);
    const QRectF left = eyeArea(landmarks, leftEye);
    const double cheekSide = (right.width() + left.width()) / 2.0 * cheekAreaSidePerEyeWidth;
    QList<QRectF> cheekAreas;
    for (const int cheek : cheeks) {
        QRectF area(0, 0, cheekSide, cheekSide);
        area.moveCenter(landmarks[cheek]);
        cheekAreas.append(area);
    }
    const std::array<double, 3> eyes = averageColor(meshInput, {right, left});
    const std::array<double, 3> skin = averageColor(meshInput, cheekAreas);
    const double eyeSum = eyes[0] + eyes[1] + eyes[2];
    const double skinSum = skin[0] + skin[1] + skin[2];
    if (eyeSum <= 0.0 || skinSum <= 0.0)
        return {eyeSum > 0.0 ? 1.0 : 0.0, 0.0};
    const double redShift = eyes[0] / eyeSum - skin[0] / skinSum;
    const double greenShift = eyes[1] / eyeSum - skin[1] / skinSum;
    return {eyeSum / skinSum, std::sqrt(redShift * redShift + greenShift * greenShift)};
}

std::optional<FaceRegion> FaceAnalyzer::analyzeFace(const DetectedFace& face, const QSizeF& imageSize,
                                                    const QString& filePath) const
{
    // One full resolution decode per face serves both the eye band and the mesh.
    DecodedArea area;
    area.normalizedRect = meshArea(face, imageSize);
    area.image = PhotoImageLoader().decodeRegion(filePath, area.normalizedRect);
    if (area.image.isNull())
        return std::nullopt;
    const QImage input = meshInput(area, face, imageSize);
    const std::optional<FaceLandmarks> landmarks = m_landmarker.landmarks(input);
    if (!landmarks || landmarks->presence < minimumPresence)
        return std::nullopt;
    const auto [brightness, tint] = eyeBrightnessAndTint(input, landmarks->points);
    return FaceRegion{face.box, eyeSharpness(area, eyeBand(face, imageSize)), eyeOpenness(landmarks->points), brightness, tint};
}

QImage FaceAnalyzer::meshInput(const DecodedArea& area, const DetectedFace& face, const QSizeF& imageSize) const
{
    // A square around the face, 1.5 times its longest side, turned so the eyes are level; outside the photo stays black.
    const double areaScale = area.image.width() / (area.normalizedRect.width() * imageSize.width());
    const double side = meshSide(face, imageSize) * areaScale;
    const double reduction = std::min(1.0, FaceLandmarker::inputSide / side);
    const QImage reduced = reduction < 1.0
                               ? area.image.scaled(area.image.size() * reduction, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                               : area.image;
    const QPointF center = toAreaPixels(area, face.box.center()) * reduction;

    QImage input(FaceLandmarker::inputSide, FaceLandmarker::inputSide, QImage::Format_RGB32);
    input.fill(Qt::black);
    QPainter painter(&input);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.translate(FaceLandmarker::inputSide / 2.0, FaceLandmarker::inputSide / 2.0);
    painter.rotate(-eyeLineDegrees(face, imageSize));
    painter.scale(FaceLandmarker::inputSide / (side * reduction), FaceLandmarker::inputSide / (side * reduction));
    painter.translate(-center);
    painter.drawImage(QPointF(), reduced);
    painter.end();
    return input;
}

double FaceAnalyzer::eyeSharpness(const DecodedArea& area, const QRectF& eyeBand) const
{
    // Every band is scaled to the same width, so the faces of one group are measured at the same scale.
    const QRect band = toAreaPixels(area, eyeBand).toAlignedRect().intersected(area.image.rect());
    if (band.isEmpty())
        return 0.0;
    return SharpnessEstimator().laplacianVariance(area.image.copy(band).scaledToWidth(eyeBandWidth, Qt::SmoothTransformation));
}

QPointF FaceAnalyzer::toPixels(const QPointF& normalized, const QSizeF& size)
{
    return QPointF(normalized.x() * size.width(), normalized.y() * size.height());
}

QPointF FaceAnalyzer::toAreaPixels(const DecodedArea& area, const QPointF& normalized)
{
    const QRectF& rect = area.normalizedRect;
    return QPointF((normalized.x() - rect.x()) * area.image.width() / rect.width(),
                   (normalized.y() - rect.y()) * area.image.height() / rect.height());
}

QRectF FaceAnalyzer::toAreaPixels(const DecodedArea& area, const QRectF& normalized)
{
    return QRectF(toAreaPixels(area, normalized.topLeft()), toAreaPixels(area, normalized.bottomRight()));
}

double FaceAnalyzer::meshSide(const DetectedFace& face, const QSizeF& imageSize)
{
    return meshSidePerFaceSide * std::max(face.box.width() * imageSize.width(), face.box.height() * imageSize.height());
}

double FaceAnalyzer::eyeLineDegrees(const DetectedFace& face, const QSizeF& imageSize)
{
    const QPointF line = toPixels(face.eyes[1], imageSize) - toPixels(face.eyes[0], imageSize);
    return qRadiansToDegrees(std::atan2(line.y(), line.x()));
}

QRectF FaceAnalyzer::eyeArea(const QList<QPointF>& landmarks, const std::array<int, 6>& eye)
{
    // The eye from corner to corner, as high as an open eye, whether the lids are open or not.
    const QLineF corners(landmarks[eye[0]], landmarks[eye[3]]);
    QRectF area(0, 0, corners.length(), corners.length() * eyeAreaHeightPerWidth);
    area.moveCenter(corners.center());
    return area;
}

std::array<double, 3> FaceAnalyzer::averageColor(const QImage& image, const QList<QRectF>& areas)
{
    std::array<double, 3> sum{};
    qsizetype count = 0;
    for (const QRectF& area : areas) {
        const QRect pixels = area.toAlignedRect().intersected(image.rect());
        for (int y = pixels.top(); y <= pixels.bottom(); ++y) {
            for (int x = pixels.left(); x <= pixels.right(); ++x) {
                const QRgb pixel = image.pixel(x, y);
                sum[0] += qRed(pixel);
                sum[1] += qGreen(pixel);
                sum[2] += qBlue(pixel);
                ++count;
            }
        }
    }
    if (count > 0) {
        for (double& channel : sum)
            channel /= count;
    }
    return sum;
}

double FaceAnalyzer::eyeAspectRatio(const QList<QPointF>& landmarks, const std::array<int, 6>& eye)
{
    // Lid opening over eye width: about 0.3 for an open eye, near 0 for a closed one.
    const double width = QLineF(landmarks[eye[0]], landmarks[eye[3]]).length();
    if (width <= 0.0)
        return 0.0;
    const double opening = QLineF(landmarks[eye[1]], landmarks[eye[5]]).length()
                           + QLineF(landmarks[eye[2]], landmarks[eye[4]]).length();
    return opening / (2.0 * width);
}
