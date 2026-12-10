#include "theme/Theme.h"

#include <QApplication>
#include <QFile>
#include <QRegularExpression>
#include <QStyleFactory>
#include <QStyleHints>

Theme::Theme(QObject* parent)
    : QObject(parent)
{
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QFile styleSheet(":/theme/Theme.qss");
    if (styleSheet.open(QIODevice::ReadOnly | QIODevice::Text))
        m_styleSheetTemplate = QString::fromUtf8(styleSheet.readAll());
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Theme::applyColors);
}

Theme::Mode Theme::mode() const
{
    return m_mode;
}

void Theme::setMode(Mode mode)
{
    m_mode = mode;
    // Also drives the native title bar; Unknown follows the Windows setting.
    const Qt::ColorScheme requested = mode == Mode::Light  ? Qt::ColorScheme::Light
                                      : mode == Mode::Dark ? Qt::ColorScheme::Dark
                                                           : Qt::ColorScheme::Unknown;
    QGuiApplication::styleHints()->setColorScheme(requested);
    applyColors();
}

QString Theme::modeName(Mode mode)
{
    switch (mode) {
    case Mode::Light:
        return "light";
    case Mode::Dark:
        return "dark";
    case Mode::System:
        break;
    }
    return "system";
}

Theme::Mode Theme::modeFromName(const QString& name)
{
    if (name == modeName(Mode::Light))
        return Mode::Light;
    if (name == modeName(Mode::Dark))
        return Mode::Dark;
    return Mode::System;
}

QColor Theme::keepColor()
{
    return QColor(46, 160, 67);
}

QColor Theme::rejectColor()
{
    return QColor(210, 50, 50);
}

void Theme::applyColors()
{
    const Colors colors = isDark() ? darkColors() : lightColors();
    QApplication::setPalette(createPalette(colors));
    qApp->setStyleSheet(createStyleSheet(colors));
}

bool Theme::isDark() const
{
    if (m_mode != Mode::System)
        return m_mode == Mode::Dark;
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

Theme::Colors Theme::lightColors()
{
    return Colors{
        .window = QColor(243, 243, 243),
        .raised = QColor(251, 251, 251),
        .base = QColor(255, 255, 255),
        .border = QColor(216, 216, 216),
        .text = QColor(28, 28, 28),
        .mutedText = QColor(104, 104, 104),
        .disabledText = QColor(160, 160, 160),
        .accent = QColor(36, 104, 214),
        .accentHover = QColor(28, 88, 186),
        .accentText = QColor(255, 255, 255),
        .keepText = QColor(28, 128, 52),
        .rejectText = QColor(196, 40, 40),
    };
}

Theme::Colors Theme::darkColors()
{
    return Colors{
        .window = QColor(32, 32, 32),
        .raised = QColor(43, 43, 43),
        .base = QColor(24, 24, 24),
        .border = QColor(58, 58, 58),
        .text = QColor(230, 230, 230),
        .mutedText = QColor(150, 150, 150),
        .disabledText = QColor(100, 100, 100),
        .accent = QColor(64, 132, 240),
        .accentHover = QColor(92, 152, 246),
        .accentText = QColor(255, 255, 255),
        .keepText = QColor(84, 196, 108),
        .rejectText = QColor(240, 104, 104),
    };
}

QPalette Theme::createPalette(const Colors& colors)
{
    QPalette palette;
    palette.setColor(QPalette::Window, colors.window);
    palette.setColor(QPalette::WindowText, colors.text);
    palette.setColor(QPalette::Base, colors.base);
    palette.setColor(QPalette::AlternateBase, colors.raised);
    palette.setColor(QPalette::Button, colors.raised);
    palette.setColor(QPalette::ButtonText, colors.text);
    palette.setColor(QPalette::Text, colors.text);
    palette.setColor(QPalette::BrightText, colors.accentText);
    palette.setColor(QPalette::PlaceholderText, colors.mutedText);
    palette.setColor(QPalette::ToolTipBase, colors.raised);
    palette.setColor(QPalette::ToolTipText, colors.text);
    palette.setColor(QPalette::Highlight, colors.accent);
    palette.setColor(QPalette::HighlightedText, colors.accentText);
    palette.setColor(QPalette::Accent, colors.accent);
    palette.setColor(QPalette::Link, colors.accent);
    palette.setColor(QPalette::LinkVisited, colors.accentHover);
    palette.setColor(QPalette::Light, colors.raised.lighter(110));
    palette.setColor(QPalette::Midlight, colors.raised);
    palette.setColor(QPalette::Mid, colors.border);
    palette.setColor(QPalette::Dark, colors.border.darker(130));
    palette.setColor(QPalette::Shadow, Qt::black);
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, colors.disabledText);
    palette.setColor(QPalette::Disabled, QPalette::Highlight, colors.border);
    return palette;
}

QString Theme::createStyleSheet(const Colors& colors) const
{
    const QHash<QString, QColor> colorByName{
        {"window", colors.window},
        {"raised", colors.raised},
        {"base", colors.base},
        {"border", colors.border},
        {"text", colors.text},
        {"mutedText", colors.mutedText},
        {"disabledText", colors.disabledText},
        {"accent", colors.accent},
        {"accentHover", colors.accentHover},
        {"accentText", colors.accentText},
        {"keepText", colors.keepText},
        {"rejectText", colors.rejectText},
    };
    QString styleSheet = m_styleSheetTemplate;
    static const QRegularExpression placeholder(R"(@(\w+))");
    QRegularExpressionMatchIterator match = placeholder.globalMatch(m_styleSheetTemplate);
    QList<QRegularExpressionMatch> matches;
    while (match.hasNext())
        matches.prepend(match.next());
    for (const QRegularExpressionMatch& found : std::as_const(matches)) {
        const auto color = colorByName.constFind(found.captured(1));
        if (color != colorByName.cend())
            styleSheet.replace(found.capturedStart(), found.capturedLength(), color->name());
    }
    return styleSheet;
}
