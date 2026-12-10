#pragma once

#include <QColor>
#include <QObject>
#include <QPalette>

class Theme : public QObject
{
    Q_OBJECT

public:
    enum class Mode
    {
        System,
        Light,
        Dark,
    };

    explicit Theme(QObject* parent = nullptr);

    Mode mode() const;
    void setMode(Mode mode);

    static QString modeName(Mode mode);
    static Mode modeFromName(const QString& name);

    static QColor keepColor();
    static QColor rejectColor();

private:
    struct Colors
    {
        QColor window;
        QColor raised;
        QColor base;
        QColor border;
        QColor text;
        QColor mutedText;
        QColor disabledText;
        QColor accent;
        QColor accentHover;
        QColor accentText;
        QColor keepText;
        QColor rejectText;
    };

    Mode m_mode = Mode::System;
    QString m_styleSheetTemplate;

    void applyColors();
    bool isDark() const;
    static Colors lightColors();
    static Colors darkColors();
    static QPalette createPalette(const Colors& colors);
    QString createStyleSheet(const Colors& colors) const;
};
