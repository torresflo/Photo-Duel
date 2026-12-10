#pragma once

#include <QWidget>

class QAction;
class QHBoxLayout;
class QLabel;
class QPushButton;

class EmptyStateView : public QWidget
{
    Q_OBJECT

public:
    explicit EmptyStateView(QWidget* parent = nullptr);

    void setContent(const QString& title, const QString& text, const QList<QAction*>& actions = {});

private:
    static constexpr int textWidth = 460;

    QLabel* m_titleLabel = nullptr;
    QLabel* m_textLabel = nullptr;
    QHBoxLayout* m_buttonLayout = nullptr;
    QList<QPushButton*> m_buttons;

    void removeButtons();
    QPushButton* createButton(QAction* action, bool isPrimary);
    static QString buttonText(const QAction* action);
};
