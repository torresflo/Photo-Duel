#include "ShortcutOverlay.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>

ShortcutOverlay::ShortcutOverlay(const QMenuBar& menus, QWidget* parent)
    : QWidget(parent)
    , m_menus(menus)
{
    hide();
}

void ShortcutOverlay::toggle()
{
    if (isVisible()) {
        close();
        return;
    }
    setGeometry(parentWidget()->rect());
    raise();
    show();
    // Any key closes the overlay: shortcuts are intercepted before they reach their actions.
    qApp->installEventFilter(this);
}

void ShortcutOverlay::close()
{
    qApp->removeEventFilter(this);
    hide();
}

bool ShortcutOverlay::eventFilter(QObject*, QEvent* event)
{
    if (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress)
        return false;
    if (event->type() == QEvent::KeyPress && !static_cast<QKeyEvent*>(event)->isAutoRepeat())
        close();
    event->accept();
    return true;
}

void ShortcutOverlay::mousePressEvent(QMouseEvent*)
{
    close();
}

void ShortcutOverlay::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0, 0, 0, 235));
    QFont titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(Qt::white);
    painter.drawText(rect().adjusted(margin, margin / 2, -margin, 0), Qt::AlignTop | Qt::AlignHCenter,
                     tr("Keyboard shortcuts — press any key to close"));

    const int top = margin + QFontMetrics(titleFont).height();
    const int columnWidth = (width() - 2 * margin) / columnCount;
    QList<int> columnBottoms(columnCount, top);
    for (const Section& section : sections()) {
        const auto column = std::min_element(columnBottoms.begin(), columnBottoms.end());
        const int columnIndex = static_cast<int>(column - columnBottoms.begin());
        const QRect area(margin + columnIndex * columnWidth, *column, columnWidth - margin / 2, height() - *column);
        *column += paintSection(painter, section, area) + margin / 2;
    }
}

int ShortcutOverlay::paintSection(QPainter& painter, const Section& section, const QRect& area) const
{
    QFont sectionFont = font();
    sectionFont.setBold(true);
    painter.setFont(sectionFont);
    painter.setPen(palette().highlight().color().lighter(140));
    const int lineHeight = QFontMetrics(sectionFont).height() + 6;
    painter.drawText(QRect(area.left(), area.top(), area.width(), lineHeight), Qt::AlignLeft | Qt::AlignVCenter, section.title);

    painter.setFont(font());
    int y = area.top() + lineHeight;
    for (const Entry& entry : section.entries) {
        const QRect line(area.left(), y, area.width(), lineHeight);
        painter.setPen(QColor(220, 220, 220));
        painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, entry.text);
        painter.setPen(Qt::white);
        painter.drawText(line, Qt::AlignRight | Qt::AlignVCenter, entry.keys);
        y += lineHeight;
    }
    return y - area.top();
}

QList<ShortcutOverlay::Section> ShortcutOverlay::sections() const
{
    QList<Section> result;
    for (const QAction* menuAction : m_menus.actions()) {
        if (!menuAction->menu())
            continue;
        const QList<Entry> menuEntries = entries(menuAction->menu()->actions());
        if (!menuEntries.isEmpty())
            result.append(Section{cleanText(menuAction->text()), menuEntries});
    }
    return result;
}

QList<ShortcutOverlay::Entry> ShortcutOverlay::entries(const QList<QAction*>& actions)
{
    QList<Entry> result;
    for (const QAction* action : actions) {
        if (const QMenu* submenu = action->menu()) {
            const QList<QAction*> subactions = submenu->actions();
            if (!subactions.isEmpty())
                result.append(Entry{cleanText(action->text()),
                                    QString("%1–%2").arg(subactions.first()->shortcut().toString(QKeySequence::NativeText),
                                                         subactions.last()->shortcut().toString(QKeySequence::NativeText))});
        } else if (!action->shortcuts().isEmpty()) {
            result.append(Entry{cleanText(action->text()), keysText(action)});
        }
    }
    return result;
}

QString ShortcutOverlay::keysText(const QAction* action)
{
    QStringList keys;
    for (const QKeySequence& shortcut : action->shortcuts().mid(0, shownShortcutsPerAction))
        keys.append(shortcut.toString(QKeySequence::NativeText));
    return keys.join("  /  ");
}

QString ShortcutOverlay::cleanText(QString text)
{
    return text.remove('&').remove("…");
}
