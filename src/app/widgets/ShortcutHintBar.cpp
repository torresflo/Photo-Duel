#include "widgets/ShortcutHintBar.h"

#include "widgets/ChipPainter.h"

#include <QPainter>

ShortcutHintBar::ShortcutHintBar(const QList<Hint>& leadingHints, const Hint& trailingHint, QWidget* parent)
    : QWidget(parent)
    , m_leadingHints(leadingHints)
    , m_trailingHint(trailingHint)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize ShortcutHintBar::sizeHint() const
{
    return QSize(hintWidth(m_trailingHint) + 2 * horizontalMargin, barHeight);
}

void ShortcutHintBar::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::AlternateBase));
    painter.fillRect(QRect(0, 0, width(), 1), palette().color(QPalette::Mid));

    const int trailingLeft = width() - horizontalMargin - hintWidth(m_trailingHint);
    paintHint(painter, trailingLeft, m_trailingHint);
    // Leading hints are ordered by importance: the ones that do not fit are left out.
    int left = horizontalMargin;
    for (const Hint& hint : std::as_const(m_leadingHints)) {
        const int width = hintWidth(hint);
        if (left + width > trailingLeft - hintSpacing)
            break;
        paintHint(painter, left, hint);
        left += width + hintSpacing;
    }
}

int ShortcutHintBar::hintWidth(const Hint& hint) const
{
    int width = 0;
    for (const QString& key : hint.keys)
        width += ChipPainter::size(fontMetrics(), key).width() + keySpacing;
    return width + descriptionSpacing - keySpacing + fontMetrics().horizontalAdvance(hint.description);
}

void ShortcutHintBar::paintHint(QPainter& painter, int left, const Hint& hint) const
{
    const ChipPainter::Style keyStyle{palette().color(QPalette::Base), palette().color(QPalette::Mid),
                                      palette().color(QPalette::Text)};
    for (const QString& key : hint.keys) {
        const QSize size = ChipPainter::size(fontMetrics(), key);
        ChipPainter::paint(painter, QRect(QPoint(left, (height() - size.height()) / 2), size), key, keyStyle);
        left += size.width() + keySpacing;
    }
    painter.setPen(palette().color(QPalette::PlaceholderText));
    const QRect descriptionRect(left - keySpacing + descriptionSpacing, 0, width(), height());
    painter.drawText(descriptionRect, Qt::AlignLeft | Qt::AlignVCenter, hint.description);
}
