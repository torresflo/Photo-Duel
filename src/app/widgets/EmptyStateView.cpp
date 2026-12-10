#include "widgets/EmptyStateView.h"

#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

EmptyStateView::EmptyStateView(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground);

    m_titleLabel = new QLabel;
    m_titleLabel->setObjectName("TitleLabel");
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_textLabel = new QLabel;
    m_textLabel->setObjectName("TextLabel");
    m_textLabel->setAlignment(Qt::AlignCenter);
    m_textLabel->setWordWrap(true);
    m_textLabel->setFixedWidth(textWidth);

    m_buttonLayout = new QHBoxLayout;
    m_buttonLayout->setSpacing(10);
    m_buttonLayout->addStretch();
    m_buttonLayout->addStretch();

    // An alignment flag would disable the label's height for width, so stretches center it.
    auto* textLayout = new QHBoxLayout;
    textLayout->addStretch();
    textLayout->addWidget(m_textLabel);
    textLayout->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addStretch();
    layout->addWidget(m_titleLabel);
    layout->addSpacing(8);
    layout->addLayout(textLayout);
    layout->addSpacing(20);
    layout->addLayout(m_buttonLayout);
    layout->addStretch();
}

void EmptyStateView::setContent(const QString& title, const QString& text, const QList<QAction*>& actions)
{
    m_titleLabel->setText(title);
    m_textLabel->setText(text);
    m_textLabel->setVisible(!text.isEmpty());
    removeButtons();
    for (qsizetype index = 0; index < actions.size(); ++index) {
        QPushButton* button = createButton(actions[index], index == 0);
        m_buttons.append(button);
        m_buttonLayout->insertWidget(m_buttonLayout->count() - 1, button);
    }
}

void EmptyStateView::removeButtons()
{
    // A button may be the one being clicked, so it is deleted once its signal has returned.
    for (QPushButton* button : std::as_const(m_buttons))
        button->deleteLater();
    m_buttons.clear();
}

QPushButton* EmptyStateView::createButton(QAction* action, bool isPrimary)
{
    auto* button = new QPushButton(buttonText(action));
    button->setProperty("primary", isPrimary);
    button->setFocusPolicy(Qt::NoFocus);
    connect(button, &QPushButton::clicked, action, &QAction::trigger);
    return button;
}

QString EmptyStateView::buttonText(const QAction* action)
{
    const QString text = action->text().remove('&');
    const QKeySequence shortcut = action->shortcut();
    return shortcut.isEmpty() ? text : QString("%1    %2").arg(text, shortcut.toString(QKeySequence::NativeText));
}
