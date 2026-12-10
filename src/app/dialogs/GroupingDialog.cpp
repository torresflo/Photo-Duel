#include "dialogs/GroupingDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QStyle>
#include <QVBoxLayout>

GroupingDialog::GroupingDialog(const GroupingParameters& parameters, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Grouping Settings"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, &GroupingDialog::restoreDefaults);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(createTimeGroup());
    layout->addWidget(createShootingGroup());
    layout->addWidget(createAppearanceGroup());
    layout->addWidget(createExactCopiesGroup());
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
    parameters.comparesWholeTimeWindow = m_wholeTimeWindowCheckBox->isChecked();
    parameters.splitsByDistance = m_distance.toggle->isChecked();
    parameters.maximumDistanceMeters = m_distance.slider->value() * metersPerStep;
    parameters.splitsByZoom = m_zoomRatio.toggle->isChecked();
    parameters.maximumZoomRatio = m_zoomRatio.slider->value() / zoomStepsPerUnit;
    parameters.splitsByOrientation = m_orientation.toggle->isChecked();
    parameters.squareTolerancePercent = m_orientation.slider->value();
    parameters.splitsByCamera = m_cameraCheckBox->isChecked();
    parameters.splitsByLens = m_lensCheckBox->isChecked();
    parameters.splitsByHashDistance = m_hashDistance.toggle->isChecked();
    parameters.maximumHashDistance = m_hashDistance.slider->value() * hashDistancePerStep;
    parameters.splitsByColorDifference = m_colorDifference.toggle->isChecked();
    parameters.maximumColorDifferencePercent = m_colorDifference.slider->value() * colorPercentPerStep;
    parameters.groupsExactDuplicates = m_exactDuplicatesCheckBox->isChecked();
    return parameters;
}

void GroupingDialog::setParameters(const GroupingParameters& parameters)
{
    m_isSettingParameters = true;
    m_timeGapSlider->setValue(static_cast<int>(parameters.maximumTimeGapMilliseconds / 1000));
    m_wholeTimeWindowCheckBox->setChecked(parameters.comparesWholeTimeWindow);
    m_distance.toggle->setChecked(parameters.splitsByDistance);
    m_distance.slider->setValue(qRound(parameters.maximumDistanceMeters / metersPerStep));
    m_zoomRatio.toggle->setChecked(parameters.splitsByZoom);
    m_zoomRatio.slider->setValue(qRound(parameters.maximumZoomRatio * zoomStepsPerUnit));
    m_orientation.toggle->setChecked(parameters.splitsByOrientation);
    m_orientation.slider->setValue(parameters.squareTolerancePercent);
    m_cameraCheckBox->setChecked(parameters.splitsByCamera);
    m_lensCheckBox->setChecked(parameters.splitsByLens);
    m_hashDistance.toggle->setChecked(parameters.splitsByHashDistance);
    m_hashDistance.slider->setValue(parameters.maximumHashDistance / hashDistancePerStep);
    m_colorDifference.toggle->setChecked(parameters.splitsByColorDifference);
    m_colorDifference.slider->setValue(parameters.maximumColorDifferencePercent / colorPercentPerStep);
    m_exactDuplicatesCheckBox->setChecked(parameters.groupsExactDuplicates);
    m_isSettingParameters = false;
    updateCaptions();
    updateEnabledSliders();
}

void GroupingDialog::done(int result)
{
    // A control changed just before closing must still regroup.
    if (m_settleTimer.isActive()) {
        m_settleTimer.stop();
        emit parametersChanged(parameters());
    }
    QDialog::done(result);
}

QGroupBox* GroupingDialog::createTimeGroup()
{
    auto* layout = new QGridLayout;
    m_timeGapLabel = new QLabel;
    m_timeGapSlider = addSlider(layout, 0, m_timeGapLabel, 1, 60);
    m_wholeTimeWindowCheckBox = addCheckBox(layout, 1, tr("Compare with every photo in the time gap, not only the previous one"));
    auto* group = new QGroupBox(tr("Time"));
    group->setLayout(layout);
    return group;
}

QGroupBox* GroupingDialog::createShootingGroup()
{
    auto* layout = new QGridLayout;
    m_distance = addThreshold(layout, 0, 1, 50);
    m_zoomRatio = addThreshold(layout, 1, 10, 30);
    m_orientation = addThreshold(layout, 2, 0, 20);
    m_cameraCheckBox = addCheckBox(layout, 3, tr("Same camera"));
    m_lensCheckBox = addCheckBox(layout, 4, tr("Same lens"));
    auto* group = new QGroupBox(tr("Shooting conditions"));
    group->setLayout(layout);
    return group;
}

QGroupBox* GroupingDialog::createAppearanceGroup()
{
    auto* layout = new QGridLayout;
    m_hashDistance = addThreshold(layout, 0, 0, 32);
    m_colorDifference = addThreshold(layout, 1, 0, 20);
    auto* group = new QGroupBox(tr("Appearance"));
    group->setLayout(layout);
    return group;
}

QGroupBox* GroupingDialog::createExactCopiesGroup()
{
    auto* layout = new QGridLayout;
    m_exactDuplicatesCheckBox = addCheckBox(layout, 0, tr("Always group exact copies, whatever their time"));
    auto* group = new QGroupBox(tr("Exact copies"));
    group->setLayout(layout);
    return group;
}

QSlider* GroupingDialog::addSlider(QGridLayout* layout, int row, QWidget* caption, int minimum, int maximum)
{
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(minimum, maximum);
    slider->setMinimumWidth(sliderMinimumWidth);
    caption->setMinimumWidth(captionWidth());
    layout->addWidget(caption, row, 0);
    layout->addWidget(slider, row, 1);
    connect(slider, &QSlider::valueChanged, this, &GroupingDialog::onControlChanged);
    return slider;
}

GroupingDialog::ThresholdControl GroupingDialog::addThreshold(QGridLayout* layout, int row, int minimum, int maximum)
{
    ThresholdControl control;
    control.toggle = new QCheckBox;
    control.slider = addSlider(layout, row, control.toggle, minimum, maximum);
    connect(control.toggle, &QCheckBox::toggled, this, &GroupingDialog::onControlChanged);
    return control;
}

QCheckBox* GroupingDialog::addCheckBox(QGridLayout* layout, int row, const QString& text)
{
    auto* checkBox = new QCheckBox(text);
    layout->addWidget(checkBox, row, 0, 1, 2);
    connect(checkBox, &QCheckBox::toggled, this, &GroupingDialog::onControlChanged);
    return checkBox;
}

int GroupingDialog::captionWidth() const
{
    const int indicatorWidth = style()->pixelMetric(QStyle::PM_IndicatorWidth)
        + style()->pixelMetric(QStyle::PM_CheckBoxLabelSpacing);
    return fontMetrics().horizontalAdvance(tr("Same orientation, square within ±20 % ")) + indicatorWidth;
}

void GroupingDialog::restoreDefaults()
{
    m_settleTimer.stop();
    setParameters(GroupingParameters{});
    emit parametersChanged(parameters());
}

void GroupingDialog::updateCaptions()
{
    const GroupingParameters current = parameters();
    m_timeGapLabel->setText(tr("Time gap ≤ %1 s").arg(current.maximumTimeGapMilliseconds / 1000));
    m_distance.toggle->setText(tr("Distance ≤ %1 m").arg(current.maximumDistanceMeters));
    m_zoomRatio.toggle->setText(tr("Zoom change ≤ %1×").arg(current.maximumZoomRatio, 0, 'f', 1));
    m_orientation.toggle->setText(tr("Same orientation, square within ±%1 %").arg(current.squareTolerancePercent));
    m_hashDistance.toggle->setText(tr("Shape difference ≤ %1").arg(current.maximumHashDistance));
    m_colorDifference.toggle->setText(tr("Color difference ≤ %1 %").arg(current.maximumColorDifferencePercent));
}

void GroupingDialog::updateEnabledSliders()
{
    for (const ThresholdControl& control : {m_distance, m_zoomRatio, m_orientation, m_hashDistance, m_colorDifference})
        control.slider->setEnabled(control.toggle->isChecked());
}

void GroupingDialog::onControlChanged()
{
    if (m_isSettingParameters)
        return;
    updateCaptions();
    updateEnabledSliders();
    m_settleTimer.start();
}
