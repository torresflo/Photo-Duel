#include "GroupingDialog.h"

#include <QCheckBox>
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

    auto* controls = new QGridLayout;
    m_timeGapSlider = addSlider(controls, 0, 1, 60, m_timeGapLabel);
    m_distanceSlider = addSlider(controls, 1, 1, 50, m_distanceLabel);
    m_hashDistanceSlider = addSlider(controls, 2, 0, 32, m_hashDistanceLabel);
    m_colorDifferenceSlider = addSlider(controls, 3, 0, 20, m_colorDifferenceLabel);
    m_zoomRatioSlider = addSlider(controls, 4, 10, 30, m_zoomRatioLabel);
    m_orientationCheckBox = addCheckBox(controls, 5, tr("Split portrait and landscape photos"));
    m_cameraCheckBox = addCheckBox(controls, 6, tr("Split photos from different cameras or lenses"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, &GroupingDialog::restoreDefaults);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(controls);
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
    parameters.maximumColorDifferencePercent = m_colorDifferenceSlider->value() * colorPercentPerStep;
    parameters.maximumZoomRatio = m_zoomRatioSlider->value() / zoomStepsPerUnit;
    parameters.splitsOrientations = m_orientationCheckBox->isChecked();
    parameters.splitsCamerasAndLenses = m_cameraCheckBox->isChecked();
    return parameters;
}

void GroupingDialog::setParameters(const GroupingParameters& parameters)
{
    const QSignalBlocker timeGapBlocker(m_timeGapSlider);
    const QSignalBlocker distanceBlocker(m_distanceSlider);
    const QSignalBlocker hashDistanceBlocker(m_hashDistanceSlider);
    const QSignalBlocker colorDifferenceBlocker(m_colorDifferenceSlider);
    const QSignalBlocker zoomRatioBlocker(m_zoomRatioSlider);
    const QSignalBlocker orientationBlocker(m_orientationCheckBox);
    const QSignalBlocker cameraBlocker(m_cameraCheckBox);
    m_timeGapSlider->setValue(static_cast<int>(parameters.maximumTimeGapMilliseconds / 1000));
    m_distanceSlider->setValue(qRound(parameters.maximumDistanceMeters / metersPerStep));
    m_hashDistanceSlider->setValue(parameters.maximumHashDistance / hashDistancePerStep);
    m_colorDifferenceSlider->setValue(parameters.maximumColorDifferencePercent / colorPercentPerStep);
    m_zoomRatioSlider->setValue(qRound(parameters.maximumZoomRatio * zoomStepsPerUnit));
    m_orientationCheckBox->setChecked(parameters.splitsOrientations);
    m_cameraCheckBox->setChecked(parameters.splitsCamerasAndLenses);
    updateLabels();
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

QSlider* GroupingDialog::addSlider(QGridLayout* layout, int row, int minimum, int maximum, QLabel*& valueLabel)
{
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(minimum, maximum);
    slider->setMinimumWidth(sliderMinimumWidth);
    valueLabel = new QLabel;
    valueLabel->setMinimumWidth(valueLabel->fontMetrics().horizontalAdvance(tr("Color difference ≤ 100 % ")));
    layout->addWidget(valueLabel, row, 0);
    layout->addWidget(slider, row, 1);
    connect(slider, &QSlider::valueChanged, this, &GroupingDialog::onControlChanged);
    return slider;
}

QCheckBox* GroupingDialog::addCheckBox(QGridLayout* layout, int row, const QString& text)
{
    auto* checkBox = new QCheckBox(text);
    layout->addWidget(checkBox, row, 0, 1, 2);
    connect(checkBox, &QCheckBox::toggled, this, &GroupingDialog::onControlChanged);
    return checkBox;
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
    m_hashDistanceLabel->setText(tr("Shape difference ≤ %1").arg(current.maximumHashDistance));
    m_colorDifferenceLabel->setText(tr("Color difference ≤ %1 %").arg(current.maximumColorDifferencePercent));
    m_zoomRatioLabel->setText(tr("Zoom change ≤ %1×").arg(current.maximumZoomRatio, 0, 'f', 1));
}

void GroupingDialog::onControlChanged()
{
    updateLabels();
    m_settleTimer.start();
}
