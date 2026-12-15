#pragma once

#include "faces/FaceParameters.h"

#include <QDialog>
#include <QTimer>

class QCheckBox;
class QGroupBox;
class QSlider;

class FaceDialog : public QDialog
{
    Q_OBJECT

public:
    FaceDialog(const FaceParameters& parameters, QWidget* parent = nullptr);

    FaceParameters parameters() const;
    void setParameters(const FaceParameters& parameters);
    void done(int result) override;

signals:
    void parametersChanged(const FaceParameters& parameters);

private:
    static constexpr int settleMilliseconds = 120;
    static constexpr int minimumOpeningPercent = 6;
    static constexpr int maximumOpeningPercent = 16;
    static constexpr int sliderMinimumWidth = 200;

    QCheckBox* m_analysisCheckBox = nullptr;
    QGroupBox* m_suggestionGroup = nullptr;
    QCheckBox* m_facesSharpnessCheckBox = nullptr;
    QCheckBox* m_closedEyesCheckBox = nullptr;
    QSlider* m_closedEyesSlider = nullptr;
    QTimer m_settleTimer;
    bool m_isSettingParameters = false;

    QGroupBox* createAnalysisGroup();
    QGroupBox* createSuggestionGroup();
    QCheckBox* createCheckBox(const QString& text);
    void restoreDefaults();
    void updateControls();
    void onControlChanged();
};
