#pragma once

#include <QLabel>
#include <QTimer>

class QGraphicsOpacityEffect;
class QPropertyAnimation;

class Toast : public QLabel
{
    Q_OBJECT

public:
    static constexpr int defaultDurationMilliseconds = 2500;

    explicit Toast(QWidget* parent);

    void showMessage(const QString& text, int durationMilliseconds = defaultDurationMilliseconds);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    static constexpr int fadeMilliseconds = 150;
    static constexpr int bottomMargin = 24;
    static constexpr int maximumWidth = 640;

    QTimer m_hideTimer;
    QGraphicsOpacityEffect* m_opacity = nullptr;
    QPropertyAnimation* m_fade = nullptr;

    void reposition();
    void fadeTo(double opacity);
    void fadeOut();
};
