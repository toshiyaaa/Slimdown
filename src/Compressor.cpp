// SPDX-License-Identifier: GPL-3.0-only
#include "Compressor.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include "Containers.h"
#include "ProcessUtil.h"

namespace {

constexpr int FrameBytes = Compressor::PreviewWidth * Compressor::PreviewHeight * 3;
constexpr int LogTailLines = 40;
constexpr int StopTimeoutMs = 8000;

bool isProgressKey(const QString& key)
{
    static const QStringList keys{
        "frame", "fps", "bitrate", "total_size", "out_time_us", "out_time_ms", "out_time",
        "dup_frames", "drop_frames", "speed", "progress"};
    return keys.contains(key) || key.startsWith(QLatin1String("stream_"));
}

} // namespace

Compressor::Compressor(QObject* parent) : QObject(parent)
{
    m_killTimer.setSingleShot(true);
    connect(&m_killTimer, &QTimer::timeout, this, [this] {
        // ffmpeg did not react to "q" in time.
        if (m_process && m_process->state() != QProcess::NotRunning) {
            m_killed = true;
            m_process->kill();
        }
    });
}

Compressor::~Compressor()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

void Compressor::start(const CompressJob& job)
{
    if (isRunning())
        return;
    m_job = job;
    m_attempt = -1;
    m_failures.clear();
    m_durationSec = -1;
    m_cancelRequested = false;
    m_audioCodecs.clear();
    m_convertAudio = false;
    startProbe();
}

void Compressor::startProbe()
{
    // "ffmpeg -i <file>" lists the streams and exits (with an error because
    // there is no output). That gives the length and the audio codecs.
    emit statusChanged(tr("動画を調べています…"));
    m_probing = true;
    m_stderrBuffer.clear();
    m_logTail.clear();
    m_killed = false;
    m_process = new QProcess(this);
    ProcessUtil::hideConsole(*m_process);
    m_process->setStandardOutputFile(QProcess::nullDevice());
    connect(m_process, &QProcess::readyReadStandardError, this, &Compressor::readStderr);
    connect(m_process, &QProcess::finished, this, &Compressor::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &Compressor::onProcessError);
    connect(m_process, &QProcess::started, this, [this] { ProcessUtil::killWithApp(*m_process); });
    m_process->start(m_job.ffmpeg, {"-hide_banner", "-nostdin", "-i", QDir::toNativeSeparators(m_job.input)});
}

QStringList Compressor::buildArgs(Encoder encoder) const
{
    QStringList args{
        // Global options first: ffmpeg ignores options after the last output.
        "-hide_banner", "-nostats", "-loglevel", "info", "-progress", "pipe:2", "-y",
        "-i", QDir::toNativeSeparators(m_job.input),
        // Output 1: the compressed file. Main video + every audio track.
        "-map", "0:v:0", "-map", "0:a?"};
    args += Encoders::videoArgs(encoder, m_job.quality);
    if (m_convertAudio)
        args += QStringList{"-c:a", "aac", "-b:a", "192k"};
    else
        args += QStringList{"-c:a", "copy"};
    const QString suffix = QFileInfo(m_job.output).suffix().toLower();
    if (suffix == QLatin1String("mp4") || suffix == QLatin1String("mov") || suffix == QLatin1String("m4v"))
        args += QStringList{"-movflags", "+faststart"};
    args += QDir::toNativeSeparators(m_job.output);

    // Output 2: small preview pictures for the window, 5 per second, raw RGB on stdout.
    args += QStringList{
        "-map", "0:v:0", "-r", "5",
        "-vf", QStringLiteral("scale=%1:%2:force_original_aspect_ratio=decrease,"
                              "pad=%1:%2:(ow-iw)/2:(oh-ih)/2")
                   .arg(PreviewWidth).arg(PreviewHeight),
        "-c:v", "rawvideo", "-pix_fmt", "rgb24", "-f", "image2pipe", "pipe:1"};
    return args;
}

void Compressor::startAttempt()
{
    ++m_attempt;
    if (m_attempt >= m_job.encoders.size()) {
        CompressResult result;
        result.outcome = CompressResult::Failed;
        result.message = tr("使えるすべての方式で圧縮に失敗しました。");
        result.details = m_failures.join(QStringLiteral("\n\n"));
        finish(result);
        return;
    }

    const Encoder encoder = m_job.encoders.at(m_attempt);
    emit statusChanged(tr("圧縮中…（%1）").arg(Encoders::label(encoder)));
    emit progressChanged(m_durationSec > 0 ? 0.0 : -1.0, -1);

    m_frameBuffer.clear();
    m_stderrBuffer.clear();
    m_logTail.clear();
    m_killed = false;

    m_process = new QProcess(this);
    ProcessUtil::hideConsole(*m_process);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &Compressor::readStdout);
    connect(m_process, &QProcess::readyReadStandardError, this, &Compressor::readStderr);
    connect(m_process, &QProcess::finished, this, &Compressor::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &Compressor::onProcessError);
    connect(m_process, &QProcess::started, this, [this] {
        ProcessUtil::killWithApp(*m_process);
        m_elapsed.start();
    });
    m_process->start(m_job.ffmpeg, buildArgs(encoder));
}

void Compressor::readStdout()
{
    m_frameBuffer += m_process->readAllStandardOutput();
    const qsizetype frames = m_frameBuffer.size() / FrameBytes;
    if (frames == 0)
        return;
    // Only the newest complete picture is worth showing.
    const auto* data = reinterpret_cast<const uchar*>(m_frameBuffer.constData()) + (frames - 1) * FrameBytes;
    QImage image(data, PreviewWidth, PreviewHeight, PreviewWidth * 3, QImage::Format_RGB888);
    emit previewFrame(image.copy());
    m_frameBuffer.remove(0, frames * FrameBytes);
}

void Compressor::readStderr()
{
    m_stderrBuffer += m_process->readAllStandardError();
    for (;;) {
        const qsizetype nl = m_stderrBuffer.indexOf('\n');
        const qsizetype cr = m_stderrBuffer.indexOf('\r');
        qsizetype end = nl;
        if (end < 0 || (cr >= 0 && cr < end))
            end = cr;
        if (end < 0)
            break;
        const QString line = QString::fromUtf8(m_stderrBuffer.left(end)).trimmed();
        m_stderrBuffer.remove(0, end + 1);
        if (!line.isEmpty())
            handleLine(line);
    }
}

void Compressor::handleLine(const QString& line)
{
    static const QRegularExpression progressRe(QStringLiteral("^([a-z0-9_]+)=(.*)$"));
    const auto match = progressRe.match(line);
    if (match.hasMatch() && isProgressKey(match.captured(1))) {
        if (match.captured(1) != QLatin1String("out_time_us"))
            return;
        bool ok = false;
        const double seconds = match.captured(2).toLongLong(&ok) / 1e6;
        if (!ok || seconds < 0)
            return;
        if (m_durationSec <= 0) {
            emit progressChanged(-1, -1);
            return;
        }
        const double percent = qMin(100.0, seconds / m_durationSec * 100.0);
        qint64 remaining = -1;
        const double elapsed = m_elapsed.elapsed() / 1000.0;
        if (elapsed > 1.0 && seconds > 0) {
            const double speed = seconds / elapsed;
            remaining = qMax<qint64>(0, static_cast<qint64>((m_durationSec - seconds) / speed));
        }
        emit progressChanged(percent, remaining);
        return;
    }

    // "  Duration: 00:01:02.34, start: ..." of the first input.
    static const QRegularExpression durationRe(QStringLiteral("^Duration:\\s*(\\d+):(\\d+):(\\d+(?:\\.\\d+)?)"));
    if (m_durationSec <= 0) {
        const auto d = durationRe.match(line);
        if (d.hasMatch()) {
            m_durationSec = d.captured(1).toInt() * 3600.0 + d.captured(2).toInt() * 60.0 + d.captured(3).toDouble();
            if (m_durationSec <= 0)
                m_durationSec = -1;
        }
    }

    // "  Stream #0:1[0x2](und): Audio: aac (LC) (mp4a / 0x6134706D), ..."
    if (m_probing) {
        static const QRegularExpression audioRe(QStringLiteral("^Stream #0:\\d+\\S*: Audio: ([A-Za-z0-9_]+)"));
        const auto a = audioRe.match(line);
        if (a.hasMatch())
            m_audioCodecs.append(a.captured(1));
    }

    m_logTail.append(line);
    while (m_logTail.size() > LogTailLines)
        m_logTail.removeFirst();
}

void Compressor::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    if (!m_process)
        return;
    m_killTimer.stop();
    readStdout();
    readStderr();
    if (!m_stderrBuffer.isEmpty()) {
        handleLine(QString::fromUtf8(m_stderrBuffer).trimmed());
        m_stderrBuffer.clear();
    }

    if (m_probing) {
        m_probing = false;
        m_process->deleteLater();
        m_process = nullptr;
        if (m_cancelRequested) {
            CompressResult result;
            result.outcome = CompressResult::Cancelled;
            result.output = m_job.output;
            finish(result); // nothing written yet
            return;
        }
        m_convertAudio = !Containers::canCopyAudio(QFileInfo(m_job.output).suffix(), m_audioCodecs);
        startAttempt();
        return;
    }

    const Encoder encoder = m_job.encoders.at(m_attempt);
    const bool cleanExit = status == QProcess::NormalExit && exitCode == 0 && !m_killed;
    m_process->deleteLater();
    m_process = nullptr;

    if (m_cancelRequested) {
        CompressResult result;
        result.outcome = CompressResult::Cancelled;
        result.output = m_job.output;
        result.encoder = encoder;
        result.partialKept = cleanExit && QFileInfo(m_job.output).size() > 0;
        if (!result.partialKept)
            QFile::remove(m_job.output); // a killed ffmpeg leaves a broken file
        finish(result);
        return;
    }

    if (cleanExit) {
        CompressResult result;
        result.outcome = CompressResult::Succeeded;
        result.output = m_job.output;
        result.encoder = encoder;
        result.audioConverted = m_convertAudio;
        finish(result);
        return;
    }

    // Keep the last lines that explain the failure, then try the next encoder.
    QStringList tail = m_logTail.mid(qMax<qsizetype>(0, m_logTail.size() - 12));
    m_failures.append(QStringLiteral("■ %1（%2）\n%3")
                          .arg(Encoders::label(encoder))
                          .arg(m_killed ? tr("停止") : tr("終了コード %1").arg(static_cast<int>(exitCode)))
                          .arg(tail.join(QLatin1Char('\n'))));
    QFile::remove(m_job.output);
    startAttempt();
}

void Compressor::onProcessError(QProcess::ProcessError error)
{
    if (error != QProcess::FailedToStart || !m_process)
        return;
    const QString reason = m_process->errorString();
    m_process->deleteLater();
    m_process = nullptr;

    CompressResult result;
    result.outcome = CompressResult::Failed;
    result.message = tr("ffmpeg を起動できませんでした。");
    result.details = QStringLiteral("%1\n%2").arg(QDir::toNativeSeparators(m_job.ffmpeg), reason);
    finish(result);
}

void Compressor::finish(CompressResult result)
{
    emit finished(result);
}

void Compressor::cancel()
{
    if (!m_process || m_cancelRequested)
        return;
    m_cancelRequested = true;
    if (m_probing) {
        m_killed = true;
        m_process->kill();
        return;
    }
    emit statusChanged(tr("中止しています…（ここまでの動画を保存しています）"));
    // "q" makes ffmpeg stop cleanly and finish writing the file so it plays.
    m_process->write("q");
    m_killTimer.start(StopTimeoutMs);
}

void Compressor::abortAndWait(int timeoutMs)
{
    if (!m_process)
        return;
    cancel();
    QProcess* process = m_process;
    if (!process->waitForFinished(timeoutMs) && m_process == process) {
        m_killed = true;
        process->kill();
        process->waitForFinished(3000);
    }
}
