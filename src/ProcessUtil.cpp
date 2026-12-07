// SPDX-License-Identifier: GPL-3.0-only
#include "ProcessUtil.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <windows.h>

namespace ProcessUtil {

void hideConsole(QProcess& process)
{
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW;
    });
}

static HANDLE appJob()
{
    // Deliberately never closed: Windows closes it when the process ends,
    // which terminates every child assigned to it.
    static const HANDLE job = [] {
        HANDLE h = CreateJobObjectW(nullptr, nullptr);
        if (h) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (!SetInformationJobObject(h, JobObjectExtendedLimitInformation, &info, sizeof(info))) {
                CloseHandle(h);
                h = nullptr;
            }
        }
        return h;
    }();
    return job;
}

void killWithApp(QProcess& process)
{
    const HANDLE job = appJob();
    const qint64 pid = process.processId();
    if (!job || pid <= 0)
        return;
    HANDLE child = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    if (child) {
        AssignProcessToJobObject(job, child);
        CloseHandle(child);
    }
}

QString findFfmpeg()
{
    const QString bundled = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("ffmpeg.exe"));
    if (QFileInfo::exists(bundled))
        return bundled;
    return QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
}

} // namespace ProcessUtil
