#include "dialogs/FaceDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

FaceDialog::FaceDialog(const FaceParameters& parameters, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Face Settings"));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, &FaceDialog::restoreDefaults);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(createAnalysisGroup());
    m_suggestionGroup = createSuggestionGroup();
    layout->addWidget(m_suggestionGroup);
    layout->addWidget(buttons);

    m_settleTimer.setSingleShot(true);
    m_settleTimer.setInterval(settleMilliseconds);
    connect(&m_settleTimer, &QTimer::timeout, this, [this] { emit parametersChanged(this->parameters()); });
    setParameters(parameters);
}

FaceParameters FaceDialog::parameters() const
{
    FaceParameters parameters;
    parameters.analyzesFaces = m_analysisCheckBox->isChecked();
    parameters.judgesSharpnessOnFaces = m_facesSharpnessCheckBox->isChecked();
    parameters.flagsClosedEyes = m_closedEyesCheckBox->isChecked();
    parameters.closedEyesOpeningPercent = m_closedEyesSlider->value() * openingPercentPerStep;
    return parameters;
}

void FaceDialog::setParameters(const FaceParameters& parameters)
{
    m_isSettingParameters = true;
    m_analysisCheckBox->setChecked(parameters.analyzesFaces);
    m_facesSharpnessCheckBox->setChecked(parameters.judgesSharpnessOnFaces);
    m_closedEyesCheckBox->setChecked(parameters.flagsClosedEyes);
    m_closedEyesSlider->setValue(parameters.closedEyesOpeningPercent / openingPercentPerStep);
    m_isSettingParameters = false;
    updateControls();
}

void FaceDialog::done(int result)
{
    // A control changed just before closing must still apply.
    if (m_settleTimer.isActive()) {
        m_settleTimer.stop();
        emit parametersChanged(parameters());
    }
    QDialog::done(result);
}

QGroupBox* FaceDialog::createAnalysisGroup()
{
    auto* layout = new QVBoxLayout;
    m_analysisCheckBox = createCheckBox(tr("Find faces and eyes while scoring sharpness"));
    auto* note = new QLabel(tr("When off, scoring is faster and suggestions use the whole frame."));
    note->setEnabled(false);
    layout->addWidget(m_analysisCheckBox);
    layout->addWidget(note);
    auto* group = new QGroupBox(tr("Analysis"));
    group->setLayout(layout);
    return group;
}

QGroupBox* FaceDialog::createSuggestionGroup()
{
    auto* layout = new QGridLayout;
    m_facesSharpnessCheckBox = createCheckBox(tr("Judge sharpness on the faces when every photo shows one"));
    m_closedEyesCheckBox = createCheckBox(QString());
    m_closedEyesSlider = new QSlider(Qt::Horizontal);
    m_closedEyesSlider->setRange(8, 17);
    m_closedEyesSlider->setMinimumWidth(sliderMinimumWidth);
    connect(m_closedEyesSlider, &QSlider::valueChanged, this, &FaceDialog::onControlChanged);
    layout->addWidget(m_facesSharpnessCheckBox, 0, 0, 1, 2);
    layout->addWidget(m_closedEyesCheckBox, 1, 0);
    layout->addWidget(m_closedEyesSlider, 1, 1);
    auto* group = new QGroupBox(tr("Suggestion"));
    group->setLayout(layout);
    return group;
}

QCheckBox* FaceDialog::createCheckBox(const QString& text)
{
    auto* checkBox = new QCheckBox(text);
    connect(checkBox, &QCheckBox::toggled, this, &FaceDialog::onControlChanged);
    return checkBox;
}

void FaceDialog::restoreDefaults()
{
    m_settleTimer.stop();
    setParameters(FaceParameters{});
    emit parametersChanged(parameters());
}

void FaceDialog::updateControls()
{
    m_closedEyesCheckBox->setText(tr("Flag closed eyes, opened below %1 % of their widest")
                                      .arg(parameters().closedEyesOpeningPercent));
    m_suggestionGroup->setEnabled(m_analysisCheckBox->isChecked());
    m_closedEyesSlider->setEnabled(m_closedEyesCheckBox->isChecked());
}

void FaceDialog::onControlChanged()
{
    if (m_isSettingParameters)
        return;
    updateControls();
    m_settleTimer.start();
}
