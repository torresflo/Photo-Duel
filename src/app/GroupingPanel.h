#pragma once

#include "GroupingParameters.h"

#include <QTimer>
#include <QWidget>

class QGridLayout;
class QLabel;
class QSlider;

class GroupingPanel : public QWidget
{
    Q_OBJECT

public:
    explicit GroupingPanel(QWidget* parent = nullptr);

    GroupingParameters parameters() const;
    void setParameters(const GroupingParameters& parameters);

signals:
    void parametersChanged(const GroupingParameters& parameters);

private:
    static constexpr int settleMilliseconds = 120;
    static constexpr int metersPerStep = 10;
    static constexpr int hashDistancePerStep = 2;

    QSlider* m_timeGapSlider = nullptr;
    QSlider* m_distanceSlider = nullptr;
    QSlider* m_hashDistanceSlider = nullptr;
    QLabel* m_timeGapLabel = nullptr;
    QLabel* m_distanceLabel = nullptr;
    QLabel* m_hashDistanceLabel = nullptr;
    QTimer m_settleTimer;

    QSlider* addSlider(QGridLayout* layout, int row, int minimum, int maximum, QLabel*& valueLabel);
    void updateLabels();
    void onSliderMoved();
};
