#pragma once

#include <QDialog>

class QAction;
class QMenuBar;
class QWidget;

class ShortcutDialog : public QDialog
{
    Q_OBJECT

public:
    struct Entry
    {
        QString text;
        QString keys;
    };

    ShortcutDialog(const QMenuBar& menus, const QList<Entry>& heldKeys, QWidget* parent = nullptr);

private:

    struct Section
    {
        QString title;
        QList<Entry> entries;
    };

    static constexpr int columnCount = 3;
    static constexpr int shownShortcutsPerAction = 2;

    static QList<Section> sections(const QMenuBar& menus, const QList<Entry>& heldKeys);
    static QList<Entry> entries(const QList<QAction*>& actions);
    static QString keysText(const QAction* action);
    static QString cleanText(QString text);
    static QWidget* createSectionBox(const Section& section);
};
