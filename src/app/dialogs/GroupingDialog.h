#pragma once

#include "grouping/GroupingParameters.h"

#include <QDialog>
#include <QTimer>

class QCheckBox;
class QGridLayout;
class QGroupBox;
class QLabel;
class QSlider;

class GroupingDialog : public QDialog
{
    Q_OBJECT

public:
    GroupingDialog(const GroupingParameters& parameters, QWidget* parent = nullptr);

    GroupingParameters parameters() const;
    void setParameters(const GroupingParameters& parameters);
    void done(int result) override;

signals:
    void parametersChanged(const GroupingParameters& parameters);

private:
    struct ThresholdControl
    {
        QCheckBox* toggle = nullptr;
        QSlider* slider = nullptr;
    };

    static constexpr int settleMilliseconds = 120;
    static constexpr int metersPerStep = 10;
    static constexpr int hashDistancePerStep = 2;
    static constexpr int colorPercentPerStep = 5;
    static constexpr double zoomStepsPerUnit = 10.0;
    static constexpr int sliderMinimumWidth = 260;

    QLabel* m_timeGapLabel = nullptr;
    QSlider* m_timeGapSlider = nullptr;
    QCheckBox* m_wholeTimeWindowCheckBox = nullptr;
    ThresholdControl m_distance;
    ThresholdControl m_zoomRatio;
    ThresholdControl m_orientation;
    QCheckBox* m_cameraCheckBox = nullptr;
    QCheckBox* m_lensCheckBox = nullptr;
    ThresholdControl m_hashDistance;
    ThresholdControl m_colorDifference;
    QCheckBox* m_exactDuplicatesCheckBox = nullptr;
    QTimer m_settleTimer;
    bool m_isSettingParameters = false;

    QGroupBox* createTimeGroup();
    QGroupBox* createShootingGroup();
    QGroupBox* createAppearanceGroup();
    QGroupBox* createExactCopiesGroup();
    QSlider* addSlider(QGridLayout* layout, int row, QWidget* caption, int minimum, int maximum);
    ThresholdControl addThreshold(QGridLayout* layout, int row, int minimum, int maximum);
    QCheckBox* addCheckBox(QGridLayout* layout, int row, const QString& text);
    int captionWidth() const;
    void restoreDefaults();
    void updateCaptions();
    void updateEnabledSliders();
    void onControlChanged();
};
