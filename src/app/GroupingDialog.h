#pragma once

#include "GroupingParameters.h"

#include <QDialog>
#include <QTimer>

class QGridLayout;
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
    static constexpr int settleMilliseconds = 120;
    static constexpr int metersPerStep = 10;
    static constexpr int hashDistancePerStep = 2;
    static constexpr int sliderMinimumWidth = 320;

    QSlider* m_timeGapSlider = nullptr;
    QSlider* m_distanceSlider = nullptr;
    QSlider* m_hashDistanceSlider = nullptr;
    QLabel* m_timeGapLabel = nullptr;
    QLabel* m_distanceLabel = nullptr;
    QLabel* m_hashDistanceLabel = nullptr;
    QTimer m_settleTimer;

    QSlider* addSlider(QGridLayout* layout, int row, int minimum, int maximum, QLabel*& valueLabel);
    void restoreDefaults();
    void updateLabels();
    void onSliderMoved();
};
