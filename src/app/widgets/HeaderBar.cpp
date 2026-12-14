#include "widgets/HeaderBar.h"

#include "trash/SystemTrash.h"

#include <QAction>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

HeaderBar::HeaderBar(QAction& applyAction, QWidget& viewModeControl, QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground);

    auto* content = new QHBoxLayout;
    content->setContentsMargins(16, 4, 16, 4);
    content->setSpacing(24);
    content->addWidget(createFolderColumn(), 1);
    content->addLayout(createNavigationSection(viewModeControl));
    content->addWidget(createDecisionCounts());
    content->addWidget(createApplyButton(applyAction));

    m_analysisProgressBar = createThinProgressBar(2);
    m_analysisProgressBar->setObjectName("AnalysisProgressBar");
    QSizePolicy policy = m_analysisProgressBar->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    m_analysisProgressBar->setSizePolicy(policy);
    m_analysisProgressBar->setVisible(false);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 1);
    layout->setSpacing(0);
    layout->addLayout(content);
    layout->addWidget(m_analysisProgressBar);

    setGroupProgress(0, 0);
    setDecisionCounts(0, 0);
}

void HeaderBar::setFolder(const QString& folderPath)
{
    m_folderLabel->setText(QFileInfo(folderPath).fileName());
    m_folderLabel->setToolTip(QDir::toNativeSeparators(folderPath));
}

void HeaderBar::setStatus(const QString& text)
{
    m_statusLabel->setText(text);
}

void HeaderBar::showAnalysisProgress(qsizetype processedPhotos, qsizetype totalPhotos)
{
    m_analysisProgressBar->setRange(0, static_cast<int>(totalPhotos));
    m_analysisProgressBar->setValue(static_cast<int>(processedPhotos));
    m_analysisProgressBar->setVisible(true);
}

void HeaderBar::hideAnalysisProgress()
{
    m_analysisProgressBar->setVisible(false);
}

void HeaderBar::setGroupProgress(qsizetype doneGroups, qsizetype totalGroups)
{
    const bool hasGroups = totalGroups > 0;
    m_groupProgressLabel->setVisible(hasGroups);
    m_groupProgressBar->setVisible(hasGroups);
    m_groupProgressLabel->setText(tr("%1 / %2 groups done").arg(doneGroups).arg(totalGroups));
    m_groupProgressBar->setRange(0, static_cast<int>(std::max<qsizetype>(totalGroups, 1)));
    m_groupProgressBar->setValue(static_cast<int>(doneGroups));
}

void HeaderBar::setDecisionCounts(qsizetype keptPhotos, qsizetype rejectedPhotos)
{
    m_keptLabel->setText(QString("✔ %1").arg(keptPhotos));
    m_rejectedLabel->setText(QString("✖ %1").arg(rejectedPhotos));
    m_applyButton->setEnabled(rejectedPhotos > 0);
    m_applyButton->setText(rejectedPhotos > 0 ? tr("Move %1 to %2").arg(rejectedPhotos).arg(SystemTrash::name()) : tr("Nothing to apply"));
}

QWidget* HeaderBar::createFolderColumn()
{
    m_folderLabel = new QLabel;
    m_folderLabel->setObjectName("FolderLabel");
    m_statusLabel = new QLabel;
    m_statusLabel->setObjectName("StatusLabel");

    auto* column = new QWidget;
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    layout->addWidget(m_folderLabel);
    layout->addWidget(m_statusLabel);
    return column;
}

QHBoxLayout* HeaderBar::createNavigationSection(QWidget& viewModeControl)
{
    auto* section = new QHBoxLayout;
    section->setAlignment(Qt::AlignVCenter);
    section->setSpacing(24);
    section->addWidget(&viewModeControl, 0, Qt::AlignBottom);
    section->addWidget(createGroupProgressColumn(), 0, Qt::AlignBottom);
    return section;
}

QWidget* HeaderBar::createGroupProgressColumn()
{
    m_groupProgressLabel = new QLabel;
    m_groupProgressLabel->setObjectName("GroupProgressLabel");
    m_groupProgressBar = createThinProgressBar(4);
    m_groupProgressBar->setFixedWidth(groupProgressWidth);

    auto* column = new QWidget;
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(m_groupProgressLabel);
    layout->addWidget(m_groupProgressBar);
    return column;
}

QWidget* HeaderBar::createDecisionCounts()
{
    m_keptLabel = new QLabel;
    m_keptLabel->setObjectName("KeptLabel");
    m_keptLabel->setToolTip(tr("Kept photos"));
    m_rejectedLabel = new QLabel;
    m_rejectedLabel->setObjectName("RejectedLabel");
    m_rejectedLabel->setToolTip(tr("Rejected photos"));

    auto* counts = new QWidget;
    auto* layout = new QHBoxLayout(counts);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
    layout->addWidget(m_keptLabel);
    layout->addWidget(m_rejectedLabel);
    return counts;
}

QPushButton* HeaderBar::createApplyButton(QAction& applyAction)
{
    m_applyButton = new QPushButton;
    m_applyButton->setProperty("primary", true);
    m_applyButton->setFocusPolicy(Qt::NoFocus);
    m_applyButton->setToolTip(tr("Apply decisions: move the rejected photos to the %1 (%2)")
                                  .arg(SystemTrash::name(), applyAction.shortcut().toString(QKeySequence::NativeText)));
    connect(m_applyButton, &QPushButton::clicked, &applyAction, &QAction::trigger);
    return m_applyButton;
}

QProgressBar* HeaderBar::createThinProgressBar(int height)
{
    auto* bar = new QProgressBar;
    bar->setTextVisible(false);
    bar->setFixedHeight(height);
    return bar;
}
