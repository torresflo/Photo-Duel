#pragma once

#include "analysis/FolderAnalyzer.h"
#include "faces/FaceParameters.h"

#include <QHash>
#include <QImage>
#include <QStringList>

class QTextStream;

class FaceLabelStudy
{
public:
    explicit FaceLabelStudy(const FolderAnalysis& analysis);

    void writeLabelSet(const QString& directoryPath, qsizetype faceBudget, QTextStream& output) const;
    void evaluate(const QString& labelsPath, QTextStream& output) const;

private:
    struct SelectedFace
    {
        qsizetype groupRow = 0;
        qsizetype position = 0;
        qsizetype photoIndex = 0;
        FaceRegion face;
    };

    struct LabeledFace
    {
        int id = 0;
        QString label;
        QString fileName;
        QPointF center;
        double width = 0.0;
    };

    struct EvaluatedFace
    {
        LabeledFace labeled;
        std::optional<FaceRegion> face;
    };

    static constexpr int tileWidth = 220;
    static constexpr int faceHeight = 220;
    static constexpr int eyesHeight = 90;
    static constexpr int captionHeight = 24;
    static constexpr int columns = 8;
    static constexpr int rowsPerSheet = 6;
    static constexpr double tileSidePerFaceSide = 1.4;
    static constexpr double maximumMatchDistancePerFaceWidth = 0.5;
    static constexpr int randomSeed = 1;
    static constexpr FaceParameters flagging{.flagsClosedEyes = true};
    static inline const QStringList labels{"open", "narrow", "closed", "hidden", "skip"};

    const FolderAnalysis& m_analysis;
    QHash<QString, qsizetype> m_photoByFileName;

    QList<qsizetype> selectGroups(qsizetype faceBudget, QTextStream& output) const;
    void takeGroups(QList<qsizetype> candidates, qsizetype faceBudget, QList<qsizetype>& selected,
                    qsizetype& faceTotal) const;
    qsizetype faceCount(qsizetype groupRow) const;
    bool hasFlaggedFace(qsizetype groupRow) const;
    bool hasHiddenFace(qsizetype groupRow) const;
    QList<SelectedFace> facesOf(const QList<qsizetype>& groupRows) const;
    void writeLabelFile(const QString& path, const QList<SelectedFace>& faces) const;
    void writeSheets(const QString& directoryPath, const QList<SelectedFace>& faces, QTextStream& output) const;
    QList<QList<qsizetype>> sheetRows(const QList<SelectedFace>& faces) const;
    QImage tile(const SelectedFace& selected, int id) const;
    static QRectF squareAround(const QRectF& box, const QSize& pixelSize);

    QList<LabeledFace> readLabels(const QString& path, QTextStream& output) const;
    static QString normalizedLabel(const QString& text);
    QList<EvaluatedFace> match(const QList<LabeledFace>& labeled) const;
    std::optional<FaceRegion> nearestFace(const LabeledFace& labeled, qsizetype photoIndex) const;
    bool isFlagged(const EvaluatedFace& evaluated, const FaceParameters& parameters) const;
    void printLabelCounts(const QList<EvaluatedFace>& faces, QTextStream& output) const;
    void printClosedEyes(const QList<EvaluatedFace>& faces, QTextStream& output) const;
    void printHiddenEyes(const QList<EvaluatedFace>& faces, QTextStream& output) const;
    void printOpennessByLabel(const QList<EvaluatedFace>& faces, QTextStream& output) const;
    void printOpeningSweep(const QList<EvaluatedFace>& faces, QTextStream& output) const;
    static QString percent(qsizetype part, qsizetype total);
};
