// SPDX-License-Identifier: GPL-3.0-only
#include "Theme.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

namespace Theme {

void apply(QApplication& app)
{
    // Dark title bar and file dialogs, whatever Windows is set to.
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette pal;
    const auto set = [&pal](QPalette::ColorRole role, const char* c) { pal.setColor(role, QColor(QLatin1String(c))); };
    set(QPalette::Window, "#121417");
    set(QPalette::WindowText, "#E3E2E8");
    set(QPalette::Base, "#1C1F24");
    set(QPalette::AlternateBase, "#252930");
    set(QPalette::Text, "#E3E2E8");
    set(QPalette::Button, "#2C3038");
    set(QPalette::ButtonText, "#E3E2E8");
    set(QPalette::BrightText, "#FFFFFF");
    set(QPalette::Light, "#2C3038");
    set(QPalette::Midlight, "#2C3038");
    set(QPalette::Mid, "#1C1F24");
    set(QPalette::Dark, "#121417");
    set(QPalette::Shadow, "#121417");
    set(QPalette::Highlight, "#14857A");
    set(QPalette::HighlightedText, "#FFFFFF");
    set(QPalette::Link, "#2BD1BE");
    set(QPalette::ToolTipBase, "#2C3038");
    set(QPalette::ToolTipText, "#E3E2E8");
    set(QPalette::PlaceholderText, "#8E9099");
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        pal.setColor(QPalette::Disabled, role, QColor(0x73, 0x75, 0x7E));
    QApplication::setPalette(pal);

    QFont font;
    font.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Yu Gothic UI")});
    font.setPointSizeF(9.5);
    QApplication::setFont(font);
    QApplication::setFont(font, "QMenuBar"); // Windows gives menus and message boxes their own font
    QApplication::setFont(font, "QMenu");
    QApplication::setFont(font, "QMessageBox");

    QFile qss(QStringLiteral(":/theme/slimdown.qss"));
    if (qss.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    else
        qWarning("theme style sheet is missing");
}

void setStyleProperty(QWidget* widget, const char* name, const QVariant& value)
{
    if (widget->property(name) == value)
        return;
    widget->setProperty(name, value);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QWidget* makePanel(QWidget* parent)
{
    auto* panel = new QWidget(parent);
    panel->setAttribute(Qt::WA_StyledBackground);
    panel->setProperty("role", QStringLiteral("panel"));
    return panel;
}

QLabel* makeLabel(const QString& text, const char* role, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setProperty("role", QString::fromLatin1(role));
    return label;
}

} // namespace Theme
