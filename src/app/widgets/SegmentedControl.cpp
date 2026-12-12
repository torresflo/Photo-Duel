#include "widgets/SegmentedControl.h"

#include <QAction>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QPushButton>

SegmentedControl::SegmentedControl(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground);
    m_buttons = new QButtonGroup(this);
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(2, 2, 2, 2);
    m_layout->setSpacing(2);
}

void SegmentedControl::addSegment(QAction* action)
{
    auto* button = new QPushButton;
    button->setCheckable(true);
    button->setChecked(action->isChecked());
    button->setEnabled(action->isEnabled());
    button->setFocusPolicy(Qt::NoFocus);
    button->setToolTip(toolTip(action));
    connect(button, &QPushButton::clicked, action, &QAction::trigger);
    connect(action, &QAction::toggled, button, &QPushButton::setChecked);
    connect(action, &QAction::enabledChanged, button, &QPushButton::setEnabled);
    m_buttons->addButton(button, static_cast<int>(m_buttons->buttons().size()));
    m_layout->addWidget(button, 1);
}

void SegmentedControl::setSegmentText(int index, const QString& text)
{
    if (QAbstractButton* button = m_buttons->button(index))
        button->setText(text);
}

QString SegmentedControl::toolTip(const QAction* action)
{
    const QString text = action->text().remove('&');
    const QKeySequence shortcut = action->shortcut();
    return shortcut.isEmpty() ? text : QString("%1 (%2)").arg(text, shortcut.toString(QKeySequence::NativeText));
}
