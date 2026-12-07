// SPDX-License-Identifier: GPL-3.0-only
#include "EncoderProbe.h"

#include <QProcess>
#include <QTimer>

#include <memory>

#include "ProcessUtil.h"

EncoderProbe::EncoderProbe(QString ffmpeg, QObject* parent)
    : QObject(parent), m_ffmpeg(std::move(ffmpeg))
{
}

void EncoderProbe::start()
{
    const auto& encoders = Encoders::all();
    m_pending = static_cast<int>(encoders.size());
    for (Encoder encoder : encoders) {
        auto* process = new QProcess(this);
        ProcessUtil::hideConsole(*process);
        process->setStandardInputFile(QProcess::nullDevice());
        process->setProcessChannelMode(QProcess::MergedChannels);

        // A real-size picture: some hardware encoders reject tiny frames.
        QStringList args{"-hide_banner", "-loglevel", "error", "-nostdin",
                         "-f", "lavfi", "-i", "color=c=gray:s=1280x720:r=30",
                         "-frames:v", "5"};
        args += Encoders::videoArgs(encoder, Quality::Standard);
        args += QStringList{"-f", "null", "-"};

        auto finishedOnce = std::make_shared<bool>(false);
        auto report = [this, process, encoder, finishedOnce](bool ok) {
            if (*finishedOnce)
                return;
            *finishedOnce = true;
            process->deleteLater();
            done(encoder, ok);
        };
        connect(process, &QProcess::finished, this,
                [process, report](int code, QProcess::ExitStatus status) {
                    process->readAll(); // discard
                    report(status == QProcess::NormalExit && code == 0);
                });
        connect(process, &QProcess::errorOccurred, this, [report](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                report(false);
        });
        connect(process, &QProcess::started, this, [process] { ProcessUtil::killWithApp(*process); });
        // A broken driver can hang; give up on that encoder after 20 seconds.
        QTimer::singleShot(20000, process, [process] {
            if (process->state() != QProcess::NotRunning)
                process->kill();
        });

        process->start(m_ffmpeg, args);
    }
}

void EncoderProbe::done(Encoder encoder, bool ok)
{
    if (ok)
        m_ok.append(encoder);
    if (--m_pending > 0)
        return;

    QList<Encoder> ordered;
    for (Encoder e : Encoders::all())
        if (m_ok.contains(e))
            ordered.append(e);
    emit finished(ordered);
}
