// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

class QProcess;

namespace ProcessUtil {

// Starts the child without a console window (no black window flashing up).
void hideConsole(QProcess& process);

// Puts a started child into a job object that is closed when Slimdown exits,
// so ffmpeg never keeps running after the app is closed or crashes.
void killWithApp(QProcess& process);

// ffmpeg.exe next to Slimdown.exe, otherwise the one on PATH. Empty if none.
QString findFfmpeg();

} // namespace ProcessUtil
