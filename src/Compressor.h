// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QImage>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

#include "Encoders.h"

struct CompressJob
{
    QString ffmpeg;
    QString input;
    QString output;
    Quality quality = Quality::Standard;
    QList<Encoder> encoders; // tried in this order until one succeeds
};

struct CompressResult
{
    enum Outcome { Succeeded, Cancelled, Failed };
    Outcome outcome = Failed;
    QString output;
    Encoder encoder = Encoder::Cpu;
    bool partialKept = false; // Cancelled: the part encoded so far was saved
    bool audioConverted = false; // audio re-encoded to AAC (container cannot hold it)
    QString message;          // Failed: short reason
    QString details;          // Failed: ffmpeg's own messages for each attempt
};

// Runs ffmpeg with QProcess on the GUI thread's event loop: no worker threads
// touch the UI, and both pipes are always read so ffmpeg never blocks.
class Compressor : public QObject
{
    Q_OBJECT
public:
    static constexpr int PreviewWidth = 480;
    static constexpr int PreviewHeight = 270;

    explicit Compressor(QObject* parent = nullptr);
    ~Compressor() override;

    void start(const CompressJob& job);
    void cancel();                      // asks ffmpeg to stop and finalize the file
    void abortAndWait(int timeoutMs);   // for closing the app
    bool isRunning() const { return m_process != nullptr; }

signals:
    void statusChanged(const QString& text);
    // percent < 0 when the length of the video is unknown; remainingSec < 0 when not known yet
    void progressChanged(double percent, qint64 remainingSec);
    void previewFrame(const QImage& image);
    void finished(const CompressResult& result);

private:
    void startProbe();
    void startAttempt();
    void readStdout();
    void readStderr();
    void handleLine(const QString& line);
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onProcessError(QProcess::ProcessError error);
    void finish(CompressResult result);
    QStringList buildArgs(Encoder encoder) const;

    CompressJob m_job;
    int m_attempt = -1;
    QProcess* m_process = nullptr;
    QByteArray m_frameBuffer;
    QByteArray m_stderrBuffer;
    QStringList m_logTail;
    QStringList m_failures;
    double m_durationSec = -1;
    QElapsedTimer m_elapsed;
    bool m_cancelRequested = false;
    bool m_probing = false;           // reading the source's streams first
    QStringList m_audioCodecs;
    bool m_convertAudio = false;
    bool m_killed = false;
    QTimer m_killTimer;
};
