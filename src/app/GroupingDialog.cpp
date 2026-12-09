#include "GroupingDialog.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

GroupingDialog::GroupingDialog(const GroupingParameters& parameters, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Grouping Settings"));

    auto* sliders = new QGridLayout;
    m_timeGapSlider = addSlider(sliders, 0, 1, 60, m_timeGapLabel);
    m_distanceSlider = addSlider(sliders, 1, 1, 50, m_distanceLabel);
    m_hashDistanceSlider = addSlider(sliders, 2, 0, 32, m_hashDistanceLabel);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, &GroupingDialog::restoreDefaults);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(sliders);
    layout->addWidget(buttons);

    m_settleTimer.setSingleShot(true);
    m_settleTimer.setInterval(settleMilliseconds);
    connect(&m_settleTimer, &QTimer::timeout, this, [this] { emit parametersChanged(this->parameters()); });
    setParameters(parameters);
}

GroupingParameters GroupingDialog::parameters() const
{
    GroupingParameters parameters;
    parameters.maximumTimeGapMilliseconds = m_timeGapSlider->value() * 1000LL;
    parameters.maximumDistanceMeters = m_distanceSlider->value() * metersPerStep;
    parameters.maximumHashDistance = m_hashDistanceSlider->value() * hashDistancePerStep;
    return parameters;
}

void GroupingDialog::setParameters(const GroupingParameters& parameters)
{
    const QSignalBlocker timeGapBlocker(m_timeGapSlider);
    const QSignalBlocker distanceBlocker(m_distanceSlider);
    const QSignalBlocker hashDistanceBlocker(m_hashDistanceSlider);
    m_timeGapSlider->setValue(static_cast<int>(parameters.maximumTimeGapMilliseconds / 1000));
    m_distanceSlider->setValue(qRound(parameters.maximumDistanceMeters / metersPerStep));
    m_hashDistanceSlider->setValue(parameters.maximumHashDistance / hashDistancePerStep);
    updateLabels();
}

void GroupingDialog::done(int result)
{
    // A slider moved just before closing must still regroup.
    if (m_settleTimer.isActive()) {
        m_settleTimer.stop();
        emit parametersChanged(parameters());
    }
    QDialog::done(result);
}

QSlider* GroupingDialog::addSlider(QGridLayout* layout, int row, int minimum, int maximum, QLabel*& valueLabel)
{
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(minimum, maximum);
    slider->setMinimumWidth(sliderMinimumWidth);
    valueLabel = new QLabel;
    valueLabel->setMinimumWidth(valueLabel->fontMetrics().horizontalAdvance(tr("Difference ≤ 64 ")));
    layout->addWidget(valueLabel, row, 0);
    layout->addWidget(slider, row, 1);
    connect(slider, &QSlider::valueChanged, this, &GroupingDialog::onSliderMoved);
    return slider;
}

void GroupingDialog::restoreDefaults()
{
    m_settleTimer.stop();
    setParameters(GroupingParameters{});
    emit parametersChanged(parameters());
}

void GroupingDialog::updateLabels()
{
    const GroupingParameters current = parameters();
    m_timeGapLabel->setText(tr("Time gap ≤ %1 s").arg(current.maximumTimeGapMilliseconds / 1000));
    m_distanceLabel->setText(tr("Distance ≤ %1 m").arg(current.maximumDistanceMeters));
    m_hashDistanceLabel->setText(tr("Difference ≤ %1").arg(current.maximumHashDistance));
}

void GroupingDialog::onSliderMoved()
{
    updateLabels();
    m_settleTimer.start();
}
