// Slimdown - video compressor
// Copyright (C) 2026 TOSHIYA INOUE
// SPDX-License-Identifier: GPL-3.0-only

#include <QApplication>
#include <QIcon>
#include <QTranslator>

#include "MainWindow.h"
#include "Theme.h"
#include "version.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Slimdown"));
    QApplication::setOrganizationName(QStringLiteral("Slimdown"));
    QApplication::setApplicationVersion(QStringLiteral(SLIMDOWN_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/app_icon.ico")));

    Theme::apply(app);
    QTranslator qtTexts; // "Yes" / "No" and other texts of Qt's own dialogs
    if (qtTexts.load(QStringLiteral(":/i18n/qtbase_ja.qm")))
        QApplication::installTranslator(&qtTexts);

    MainWindow window;
    window.show();
    return app.exec();
}
