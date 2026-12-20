// SPDX-License-Identifier: GPL-3.0-only
// Operates the real window (compress, cancel) and saves pictures of it.
// Usage: slimdown_ui_test <short video> <long video> <picture folder>
// ffmpeg.exe is taken from the folder of this program, or from PATH.

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QTranslator>
#include <cstdio>
#include <functional>

#include "MainWindow.h"
#include "Theme.h"

static int g_failures = 0;
static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        ++g_failures;
}

static bool waitFor(const std::function<bool()>& ready, int timeoutMs)
{
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < timeoutMs)
        QApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 20);
    return ready();
}

int main(int argc, char* argv[])
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Slimdown-ui-test")); // not the user's settings
    QApplication::setOrganizationName(QStringLiteral("Slimdown-ui-test"));
    if (argc < 4) {
        std::printf("usage: slimdown_ui_test <short video> <long video> <picture folder>\n");
        return 2;
    }
    const QStringList args = QApplication::arguments();
    const QDir pictures(args.at(3));
    pictures.mkpath(QStringLiteral("."));
    for (const QString& video : {args.at(1), args.at(2)})
        QFile::remove(QString(video).replace(QStringLiteral(".mp4"), QStringLiteral("_compressed.mp4")));

    Theme::apply(app);
    QTranslator qtTexts;
    check(qtTexts.load(QStringLiteral(":/i18n/qtbase_ja.qm")), "Qt's Japanese texts");
    QApplication::installTranslator(&qtTexts);

    // Message boxes block: take a picture and close them.
    int boxes = 0;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, [&] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            box->grab().save(pictures.filePath(QStringLiteral("box%1.png").arg(++boxes)));
            box->buttons().constLast()->click();
        }
    });
    closer.start(400);

    MainWindow window;
    window.show();
    auto* start = window.findChild<QPushButton*>(QStringLiteral("startButton"));
    auto* cancel = window.findChild<QPushButton*>(QStringLiteral("cancelButton"));
    auto* state = window.findChild<QLabel*>(QStringLiteral("state"));
    const auto picture = [&](const char* name) {
        QApplication::processEvents();
        window.grab().save(pictures.filePath(QString::fromLatin1(name)));
    };

    check(waitFor([&] { return start->isEnabled(); }, 30000), "encoder check finished");
    check(!cancel->isEnabled(), "cancel is off while idle");
    picture("idle.png");

    window.setInputFile(args.at(1));
    start->click();
    check(state->property("tone") == QStringLiteral("live"), "state: compressing");
    check(waitFor([&] { return start->isEnabled(); }, 120000), "short video finished");
    check(state->property("tone") == QStringLiteral("ready"), "state: done");
    check(boxes == 1, "result was shown");
    picture("done.png");

    window.setInputFile(args.at(2));
    start->click();
    QElapsedTimer t;
    t.start();
    waitFor([&] { return t.elapsed() > 2500 || start->isEnabled(); }, 3000);
    check(!start->isEnabled() && cancel->isEnabled(), "long video is being compressed");
    picture("running.png");
    cancel->click();
    check(waitFor([&] { return start->isEnabled(); }, 15000), "cancel finished");
    check(state->property("tone").toString().isEmpty(), "state: cancelled");
    picture("cancelled.png");

    std::printf("\n%s (%d failure(s))\n", g_failures ? "FAILED" : "ALL PASSED", g_failures);
    return g_failures ? 1 : 0;
}
