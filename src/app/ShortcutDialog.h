#pragma once

#include <QDialog>

class QAction;
class QMenuBar;
class QWidget;

class ShortcutDialog : public QDialog
{
    Q_OBJECT

public:
    ShortcutDialog(const QMenuBar& menus, QWidget* parent = nullptr);

private:
    struct Entry
    {
        QString text;
        QString keys;
    };

    struct Section
    {
        QString title;
        QList<Entry> entries;
    };

    static constexpr int columnCount = 3;
    static constexpr int shownShortcutsPerAction = 2;

    static QList<Section> sections(const QMenuBar& menus);
    static QList<Entry> entries(const QList<QAction*>& actions);
    static QString keysText(const QAction* action);
    static QString cleanText(QString text);
    static QWidget* createSectionBox(const Section& section);
};
