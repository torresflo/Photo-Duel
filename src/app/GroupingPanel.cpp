#include "GroupingPanel.h"

#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>

GroupingPanel::GroupingPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QGridLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    m_timeGapSlider = addSlider(layout, 0, 1, 60, m_timeGapLabel);
    m_distanceSlider = addSlider(layout, 1, 1, 50, m_distanceLabel);
    m_hashDistanceSlider = addSlider(layout, 2, 0, 32, m_hashDistanceLabel);

    auto* defaultsButton = new QPushButton(tr("Defaults"));
    defaultsButton->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(defaultsButton, 3, 1, Qt::AlignRight);
    connect(defaultsButton, &QPushButton::clicked, this, [this] {
        setParameters(GroupingParameters{});
        emit parametersChanged(parameters());
    });

    m_settleTimer.setSingleShot(true);
    m_settleTimer.setInterval(settleMilliseconds);
    connect(&m_settleTimer, &QTimer::timeout, this, [this] { emit parametersChanged(parameters()); });
    setParameters(GroupingParameters{});
}

GroupingParameters GroupingPanel::parameters() const
{
    GroupingParameters parameters;
    parameters.maximumTimeGapMilliseconds = m_timeGapSlider->value() * 1000LL;
    parameters.maximumDistanceMeters = m_distanceSlider->value() * metersPerStep;
    parameters.maximumHashDistance = m_hashDistanceSlider->value() * hashDistancePerStep;
    return parameters;
}

void GroupingPanel::setParameters(const GroupingParameters& parameters)
{
    const QSignalBlocker timeGapBlocker(m_timeGapSlider);
    const QSignalBlocker distanceBlocker(m_distanceSlider);
    const QSignalBlocker hashDistanceBlocker(m_hashDistanceSlider);
    m_timeGapSlider->setValue(static_cast<int>(parameters.maximumTimeGapMilliseconds / 1000));
    m_distanceSlider->setValue(qRound(parameters.maximumDistanceMeters / metersPerStep));
    m_hashDistanceSlider->setValue(parameters.maximumHashDistance / hashDistancePerStep);
    updateLabels();
}

QSlider* GroupingPanel::addSlider(QGridLayout* layout, int row, int minimum, int maximum, QLabel*& valueLabel)
{
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(minimum, maximum);
    slider->setFocusPolicy(Qt::NoFocus);
    valueLabel = new QLabel;
    valueLabel->setMinimumWidth(valueLabel->fontMetrics().horizontalAdvance(tr("Difference ≤ 64 ")));
    layout->addWidget(valueLabel, row, 0);
    layout->addWidget(slider, row, 1);
    connect(slider, &QSlider::valueChanged, this, &GroupingPanel::onSliderMoved);
    return slider;
}

void GroupingPanel::updateLabels()
{
    const GroupingParameters current = parameters();
    m_timeGapLabel->setText(tr("Time gap ≤ %1 s").arg(current.maximumTimeGapMilliseconds / 1000));
    m_distanceLabel->setText(tr("Distance ≤ %1 m").arg(current.maximumDistanceMeters));
    m_hashDistanceLabel->setText(tr("Difference ≤ %1").arg(current.maximumHashDistance));
}

void GroupingPanel::onSliderMoved()
{
    updateLabels();
    m_settleTimer.start();
}
