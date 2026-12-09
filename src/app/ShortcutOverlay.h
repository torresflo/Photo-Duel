#pragma once

#include <QWidget>

class QAction;
class QMenuBar;

class ShortcutOverlay : public QWidget
{
    Q_OBJECT

public:
    ShortcutOverlay(const QMenuBar& menus, QWidget* parent);

    void toggle();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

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
    static constexpr int margin = 40;
    static constexpr int shownShortcutsPerAction = 2;

    const QMenuBar& m_menus;

    void close();
    QList<Section> sections() const;
    static QList<Entry> entries(const QList<QAction*>& actions);
    static QString keysText(const QAction* action);
    static QString cleanText(QString text);
    int paintSection(QPainter& painter, const Section& section, const QRect& area) const;
};
