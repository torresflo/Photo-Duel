#include "faces/FaceAnalysis.h"

#include <QTest>

class FaceAnalysisTest : public QObject
{
    Q_OBJECT

private slots:
    void bytesRoundTrip()
    {
        FaceAnalysis analysis;
        analysis.faces.append(FaceRegion{QRectF(0.1, 0.2, 0.3, 0.4), 123.5, 0.31, 0.6, 0.02});
        analysis.faces.append(FaceRegion{QRectF(0.5, 0.25, 0.125, 0.25), 0.0, 0.04});

        QCOMPARE(FaceAnalysis::fromBytes(analysis.toBytes()), analysis);
    }

    void photoWithoutFacesIsStoredAsNonEmptyValue()
    {
        const QByteArray bytes = FaceAnalysis().toBytes();

        QVERIFY(!bytes.isEmpty());
        QCOMPARE(FaceAnalysis::fromBytes(bytes), FaceAnalysis());
    }

    void rejectsMalformedBytes()
    {
        FaceAnalysis analysis;
        analysis.faces.append(FaceRegion{QRectF(0.1, 0.2, 0.3, 0.4), 1.0});

        QVERIFY(!FaceAnalysis::fromBytes(analysis.toBytes().chopped(1)));
        QVERIFY(!FaceAnalysis::fromBytes(QByteArray("ab")));
    }

    void sharpnessIsTheLeastSharpFace()
    {
        FaceAnalysis analysis;
        QVERIFY(!analysis.sharpness());
        analysis.faces.append(FaceRegion{QRectF(0.1, 0.1, 0.2, 0.2), 40.0});
        analysis.faces.append(FaceRegion{QRectF(0.6, 0.1, 0.2, 0.2), 15.0});

        QCOMPARE(analysis.sharpness(), 15.0);
    }
};

QTEST_GUILESS_MAIN(FaceAnalysisTest)
#include "FaceAnalysisTest.moc"
