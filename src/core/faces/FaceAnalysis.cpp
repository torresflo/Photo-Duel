#include "faces/FaceAnalysis.h"

#include <QtEndian>

#include <algorithm>

std::optional<FaceAnalysis> FaceAnalysis::fromBytes(const QByteArray& bytes)
{
    if (bytes.size() < qsizetype(sizeof(quint32)))
        return std::nullopt;
    const qsizetype faceCount = qFromLittleEndian<quint32>(bytes.constData());
    const qsizetype faceSize = valuesPerFace * qsizetype(sizeof(double));
    if (bytes.size() != qsizetype(sizeof(quint32)) + faceCount * faceSize)
        return std::nullopt;

    FaceAnalysis analysis;
    const char* data = bytes.constData() + sizeof(quint32);
    for (qsizetype face = 0; face < faceCount; ++face) {
        double values[valuesPerFace];
        for (qsizetype value = 0; value < valuesPerFace; ++value)
            values[value] = qFromLittleEndian<double>(data + (face * valuesPerFace + value) * sizeof(double));
        analysis.faces.append(FaceRegion{QRectF(values[0], values[1], values[2], values[3]), values[4], values[5], values[6], values[7]});
    }
    return analysis;
}

QByteArray FaceAnalysis::toBytes() const
{
    // The face count comes first, so a photo without faces is stored as a non-empty value.
    QByteArray bytes(sizeof(quint32) + faces.size() * valuesPerFace * sizeof(double), Qt::Uninitialized);
    qToLittleEndian(quint32(faces.size()), bytes.data());
    char* data = bytes.data() + sizeof(quint32);
    for (const FaceRegion& face : faces) {
        for (const double value :
             {face.box.x(), face.box.y(), face.box.width(), face.box.height(), face.sharpness, face.eyeOpenness,
              face.eyeBrightness, face.eyeTint}) {
            qToLittleEndian(value, data);
            data += sizeof(double);
        }
    }
    return bytes;
}

std::optional<double> FaceAnalysis::sharpness() const
{
    // A photo is only as good as its least sharp face.
    if (faces.isEmpty())
        return std::nullopt;
    return std::min_element(faces.cbegin(), faces.cend(), [](const FaceRegion& first, const FaceRegion& second) {
               return first.sharpness < second.sharpness;
           })->sharpness;
}
