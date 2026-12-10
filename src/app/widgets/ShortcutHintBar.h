#pragma once

#include <QWidget>

class ShortcutHintBar : public QWidget
{
    Q_OBJECT

public:
    struct Hint
    {
        QStringList keys;
        QString description;
    };

    ShortcutHintBar(const QList<Hint>& leadingHints, const Hint& trailingHint, QWidget* parent = nullptr);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    static constexpr int horizontalMargin = 12;
    static constexpr int hintSpacing = 18;
    static constexpr int keySpacing = 3;
    static constexpr int descriptionSpacing = 6;
    static constexpr int barHeight = 32;

    QList<Hint> m_leadingHints;
    Hint m_trailingHint;

    int hintWidth(const Hint& hint) const;
    void paintHint(QPainter& painter, int left, const Hint& hint) const;
};
