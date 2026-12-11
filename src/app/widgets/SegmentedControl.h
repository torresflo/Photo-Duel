#pragma once

#include <QWidget>

class QAction;
class QButtonGroup;
class QHBoxLayout;

class SegmentedControl : public QWidget
{
    Q_OBJECT

public:
    explicit SegmentedControl(QWidget* parent = nullptr);

    void addSegment(QAction* action);
    void setSegmentText(int index, const QString& text);
    void setSegmentEnabled(int index, bool enabled);
    void setCurrentIndex(int index);

private:
    QHBoxLayout* m_layout = nullptr;
    QButtonGroup* m_buttons = nullptr;

    static QString toolTip(const QAction* action);
};
