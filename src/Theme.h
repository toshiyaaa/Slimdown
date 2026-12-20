// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Application look (same family as VidDeck Flat and FluidHead).
// Styling goes through the "role" / "kind" / "tone" properties and theme/slimdown.qss.

#include <QLabel>
#include <QString>
#include <QVariant>

class QApplication;

namespace Theme {

void apply(QApplication& app);

// Sets a dynamic property used by the style sheet and re-polishes the widget if it changed.
void setStyleProperty(QWidget* widget, const char* name, const QVariant& value);

QWidget* makePanel(QWidget* parent);
QLabel* makeLabel(const QString& text, const char* role, QWidget* parent);

} // namespace Theme
