#include "widgets/Toast.h"

#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>

Toast::Toast(QWidget* parent)
    : QLabel(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_StyledBackground);
    setAlignment(Qt::AlignCenter);
    setWordWrap(true);
    setMaximumWidth(maximumWidth);

    m_opacity = new QGraphicsOpacityEffect(this);
    m_opacity->setOpacity(0.0);
    setGraphicsEffect(m_opacity);
    m_fade = new QPropertyAnimation(m_opacity, "opacity", this);
    m_fade->setDuration(fadeMilliseconds);
    connect(m_fade, &QPropertyAnimation::finished, this, [this] {
        if (m_opacity->opacity() == 0.0)
            hide();
    });

    m_hideTimer.setSingleShot(true);
    connect(&m_hideTimer, &QTimer::timeout, this, &Toast::fadeOut);
    parent->installEventFilter(this);
    hide();
}

void Toast::showMessage(const QString& text, int durationMilliseconds)
{
    setText(text);
    reposition();
    show();
    raise();
    fadeTo(1.0);
    m_hideTimer.start(durationMilliseconds);
}

bool Toast::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
        reposition();
    return QLabel::eventFilter(watched, event);
}

void Toast::reposition()
{
    adjustSize();
    const QRect area = parentWidget()->rect();
    move(area.center().x() - width() / 2, area.bottom() - bottomMargin - height());
}

void Toast::fadeTo(double opacity)
{
    m_fade->stop();
    m_fade->setStartValue(m_opacity->opacity());
    m_fade->setEndValue(opacity);
    m_fade->start();
}

void Toast::fadeOut()
{
    fadeTo(0.0);
}
