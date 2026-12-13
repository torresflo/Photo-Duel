#include "dialogs/ShortcutDialog.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QVBoxLayout>

ShortcutDialog::ShortcutDialog(const QMenuBar& menus, const QList<Entry>& heldKeys, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Keyboard Shortcuts"));

    auto* columns = new QHBoxLayout;
    QList<QVBoxLayout*> columnLayouts;
    QList<qsizetype> columnEntryCounts(columnCount, 0);
    for (int column = 0; column < columnCount; ++column) {
        columnLayouts.append(new QVBoxLayout);
        columns->addLayout(columnLayouts.last());
    }
    for (const Section& section : sections(menus, heldKeys)) {
        const auto shortest = std::min_element(columnEntryCounts.begin(), columnEntryCounts.end());
        *shortest += section.entries.size() + 1;
        columnLayouts[shortest - columnEntryCounts.begin()]->addWidget(createSectionBox(section));
    }
    for (QVBoxLayout* columnLayout : std::as_const(columnLayouts))
        columnLayout->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(columns);
    layout->addWidget(buttons);
}

QWidget* ShortcutDialog::createSectionBox(const Section& section)
{
    auto* box = new QGroupBox(section.title);
    auto* layout = new QGridLayout(box);
    layout->setColumnStretch(0, 1);
    layout->setHorizontalSpacing(24);
    for (int row = 0; row < section.entries.size(); ++row) {
        const Entry& entry = section.entries[row];
        auto* keys = new QLabel(QString("<b>%1</b>").arg(entry.keys.toHtmlEscaped()));
        layout->addWidget(new QLabel(entry.text), row, 0);
        layout->addWidget(keys, row, 1, Qt::AlignRight);
    }
    return box;
}

QList<ShortcutDialog::Section> ShortcutDialog::sections(const QMenuBar& menus, const QList<Entry>& heldKeys)
{
    QList<Section> result;
    for (const QAction* menuAction : menus.actions()) {
        if (!menuAction->menu())
            continue;
        const QList<Entry> menuEntries = entries(menuAction->menu()->actions());
        if (!menuEntries.isEmpty())
            result.append(Section{cleanText(menuAction->text()), menuEntries});
    }
    if (!heldKeys.isEmpty())
        result.append(Section{tr("Hold"), heldKeys});
    return result;
}

QList<ShortcutDialog::Entry> ShortcutDialog::entries(const QList<QAction*>& actions)
{
    QList<Entry> result;
    for (const QAction* action : actions) {
        if (const QMenu* submenu = action->menu()) {
            const QList<QAction*> subactions = submenu->actions();
            if (!subactions.isEmpty() && !subactions.first()->shortcut().isEmpty())
                result.append(Entry{cleanText(action->text()),
                                    QString("%1–%2").arg(subactions.first()->shortcut().toString(QKeySequence::NativeText),
                                                         subactions.last()->shortcut().toString(QKeySequence::NativeText))});
        } else if (!action->shortcuts().isEmpty()) {
            result.append(Entry{cleanText(action->text()), keysText(action)});
        }
    }
    return result;
}

QString ShortcutDialog::keysText(const QAction* action)
{
    QStringList keys;
    for (const QKeySequence& shortcut : action->shortcuts().mid(0, shownShortcutsPerAction))
        keys.append(shortcut.toString(QKeySequence::NativeText));
    return keys.join("  /  ");
}

QString ShortcutDialog::cleanText(QString text)
{
    return text.remove('&').remove("…");
}
