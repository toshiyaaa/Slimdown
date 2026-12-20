// SPDX-License-Identifier: GPL-3.0-only
// Headless checks of the real ffmpeg pipeline: encoder probe, every working
// encoder, fallback, cancel, failure reporting and abort.
// Usage: slimdown_selftest <ffmpeg.exe> <work dir> [<full ffmpeg.exe>]
// The optional full ffmpeg (with x265, ProRes, VP9, AV1 ... encoders) makes
// source files in many formats; each is then compressed the way the app does.

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>
#include <cstdio>

#include "Compressor.h"
#include "Containers.h"
#include "EncoderProbe.h"
#include "ProcessUtil.h"

static int g_failures = 0;
static void check(bool ok, const QString& what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", qPrintable(what));
    if (!ok)
        ++g_failures;
}

static bool runFfmpeg(const QString& ffmpeg, const QStringList& args)
{
    QProcess p;
    ProcessUtil::hideConsole(p);
    p.start(ffmpeg, args);
    p.waitForFinished(300000);
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

static bool decodes(const QString& ffmpeg, const QString& file)
{
    return runFfmpeg(ffmpeg, {"-v", "error", "-xerror", "-i", file, "-f", "null", "-"});
}

struct Run
{
    CompressResult result;
    int previews = 0;
    double lastPercent = -2;
    qint64 lastRemaining = -1;
};

static Run compress(const CompressJob& job, int cancelAfterMs = -1, bool abort = false)
{
    Compressor compressor;
    Run run;
    QEventLoop loop;
    bool done = false;
    QObject::connect(&compressor, &Compressor::previewFrame, [&](const QImage& img) {
        if (img.width() == Compressor::PreviewWidth && img.height() == Compressor::PreviewHeight)
            ++run.previews;
    });
    QObject::connect(&compressor, &Compressor::progressChanged, [&](double p, qint64 r) {
        run.lastPercent = p;
        if (r >= 0)
            run.lastRemaining = r;
    });
    QObject::connect(&compressor, &Compressor::finished, [&](const CompressResult& r) {
        run.result = r;
        done = true;
        loop.quit();
    });
    compressor.start(job);
    if (cancelAfterMs >= 0) {
        QTimer::singleShot(cancelAfterMs, [&] {
            if (abort)
                compressor.abortAndWait(8000);
            else
                compressor.cancel();
        });
    }
    QTimer::singleShot(600000, &loop, &QEventLoop::quit);
    if (!done)
        loop.exec();
    return run;
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (argc < 3) {
        std::printf("usage: slimdown_selftest <ffmpeg.exe> <work dir>\n");
        return 2;
    }
    const QString ffmpeg = QString::fromLocal8Bit(argv[1]);
    QDir work(QString::fromLocal8Bit(argv[2]));
    work.mkpath(".");

    // Test media: 10 s and 60 s, 1280x720, stereo AAC, deliberately high bitrate.
    const QString shortIn = work.filePath("short.mp4");
    const QString longIn = work.filePath("long.mp4");
    for (auto [path, secs] : {std::pair{shortIn, 10}, std::pair{longIn, 60}}) {
        check(runFfmpeg(ffmpeg, {"-y", "-v", "error", "-f", "lavfi", "-i",
                                 QString("testsrc2=s=1280x720:r=30:d=%1").arg(secs),
                                 "-f", "lavfi", "-i", QString("sine=f=440:d=%1").arg(secs),
                                 "-c:v", "libx264", "-preset", "ultrafast", "-crf", "8",
                                 "-c:a", "aac", "-shortest", path}),
              "make test video " + QFileInfo(path).fileName());
    }
    const qint64 shortSize = QFileInfo(shortIn).size();

    // 1. Probe
    QList<Encoder> available;
    {
        EncoderProbe probe(ffmpeg);
        QEventLoop loop;
        QObject::connect(&probe, &EncoderProbe::finished, [&](const QList<Encoder>& a) {
            available = a;
            loop.quit();
        });
        probe.start();
        loop.exec();
    }
    QStringList names;
    for (Encoder e : available)
        names << Encoders::label(e);
    std::printf("available: %s\n", qPrintable(names.join(", ")));
    check(available.contains(Encoder::Cpu), "probe finds CPU (x264)");

    // 2. Every working encoder on its own, every quality on CPU
    for (Encoder e : available) {
        for (Quality q : {Quality::High, Quality::Standard, Quality::Small}) {
            if (e != Encoder::Cpu && q != Quality::Standard)
                continue;
            CompressJob job{ffmpeg, shortIn,
                            work.filePath(QString("out_%1_%2.mp4").arg(Encoders::ffmpegName(e)).arg(int(q))), q, {e}};
            const Run run = compress(job);
            const QString name = Encoders::label(e) + " / " + Encoders::qualityLabel(q);
            check(run.result.outcome == CompressResult::Succeeded, name + ": succeeded");
            check(run.result.encoder == e, name + ": used the requested encoder");
            const qint64 size = QFileInfo(job.output).size();
            std::printf("     %s -> %lld bytes (input %lld)\n", qPrintable(name), size, shortSize);
            check(size > 0 && size < shortSize, name + ": smaller than input");
            check(decodes(ffmpeg, job.output), name + ": output decodes");
            check(run.previews >= 10, name + QString(": preview frames (%1)").arg(run.previews));
            check(run.lastPercent > 90, name + QString(": progress reached %1%").arg(run.lastPercent));
        }
    }

    // 3. Fallback: an encoder that is not there first, CPU second
    {
        Encoder missing = Encoder::Cpu;
        for (Encoder e : {Encoder::Nvidia, Encoder::Intel, Encoder::Amd})
            if (!available.contains(e))
                missing = e;
        if (missing != Encoder::Cpu) {
            CompressJob job{ffmpeg, shortIn, work.filePath("out_fallback.mp4"), Quality::Standard,
                            {missing, Encoder::Cpu}};
            const Run run = compress(job);
            check(run.result.outcome == CompressResult::Succeeded && run.result.encoder == Encoder::Cpu,
                  "fallback from " + Encoders::label(missing) + " to CPU");
            check(decodes(ffmpeg, job.output), "fallback output decodes");
        } else {
            std::printf("SKIP fallback (every encoder works here)\n");
        }
    }

    // 4. Cancel keeps a playable partial file
    {
        CompressJob job{ffmpeg, longIn, work.filePath("out_cancel.mp4"), Quality::High, {Encoder::Cpu}};
        QElapsedTimer t;
        t.start();
        const Run run = compress(job, 1500);
        check(run.result.outcome == CompressResult::Cancelled, "cancel: outcome");
        check(run.result.partialKept, "cancel: partial file kept");
        check(t.elapsed() < 10000, QString("cancel: stopped quickly (%1 ms)").arg(t.elapsed()));
        check(decodes(ffmpeg, job.output), "cancel: partial file decodes");
    }

    // 5. Abort (used when the window is closed)
    {
        CompressJob job{ffmpeg, longIn, work.filePath("out_abort.mp4"), Quality::High, {Encoder::Cpu}};
        const Run run = compress(job, 1500, true);
        check(run.result.outcome == CompressResult::Cancelled, "abort: outcome");
    }

    // 6. Not a video: fails with ffmpeg's reason, no output left behind
    {
        const QString bogus = work.filePath("not_a_video.mp4");
        QFile f(bogus);
        f.open(QIODevice::WriteOnly);
        f.write("this is not a video");
        f.close();
        CompressJob job{ffmpeg, bogus, work.filePath("out_bogus.mp4"), Quality::Standard, available};
        const Run run = compress(job);
        check(run.result.outcome == CompressResult::Failed, "bad input: failed");
        check(!run.result.details.isEmpty(), "bad input: details present");
        std::printf("     details: %s\n", qPrintable(run.result.details.left(300).replace('\n', " / ")));
        check(!QFileInfo::exists(job.output), "bad input: no output left");
    }

    // 7. Missing ffmpeg
    {
        CompressJob job{work.filePath("no-such-ffmpeg.exe"), shortIn, work.filePath("out_noffmpeg.mp4"),
                        Quality::Standard, {Encoder::Cpu}};
        const Run run = compress(job);
        check(run.result.outcome == CompressResult::Failed, "missing ffmpeg: reported");
    }

    // 8. Many source formats, compressed the way the app does (automatic encoder)
    if (argc >= 4) {
        const QString gen = QString::fromLocal8Bit(argv[3]);
        struct Fmt { const char* file; QStringList args; bool expectAacConversion; };
        const QStringList av{"-f", "lavfi", "-i", "testsrc2=s=1280x720:r=30:d=4", "-f", "lavfi", "-i", "sine=d=4"};
        const QList<Fmt> formats{
            {"src_hevc.mp4", {"-c:v", "libx265", "-c:a", "aac"}, false},
            {"src_hevc10.mkv", {"-c:v", "libx265", "-pix_fmt", "yuv420p10le", "-c:a", "aac"}, false},
            {"src_prores.mov", {"-c:v", "prores_ks", "-c:a", "pcm_s16le"}, false},
            {"src_prores_pcm.mp4", {"-c:v", "prores_ks", "-c:a", "pcm_s24le", "-f", "mov"}, true},
            {"src_h264_422_10.mov", {"-c:v", "libx264", "-pix_fmt", "yuv422p10le", "-c:a", "pcm_s24le"}, false},
            {"src_mpeg2.ts", {"-c:v", "mpeg2video", "-c:a", "mp2"}, false},
            {"src_avchd.mts", {"-c:v", "libx264", "-c:a", "ac3"}, false},
            {"src_vp9.webm", {"-c:v", "libvpx-vp9", "-deadline", "realtime", "-c:a", "libopus"}, false},
            {"src_av1.mkv", {"-c:v", "libsvtav1", "-c:a", "libopus"}, false},
            {"src_av1.mp4", {"-c:v", "libsvtav1", "-c:a", "aac"}, false},
            {"src_mjpeg.avi", {"-c:v", "mjpeg", "-c:a", "pcm_s16le"}, false},
            {"src_wmv.wmv", {"-c:v", "wmv2", "-c:a", "wmav2"}, false},
            {"src_vorbis.mp4", {"-c:v", "libx264", "-c:a", "libvorbis", "-f", "matroska"}, true},
        };
        for (const Fmt& f : formats) {
            const QString in = work.filePath(f.file);
            QStringList args{"-y", "-v", "error"};
            args += av;
            args += f.args;
            args += in;
            if (!runFfmpeg(gen, args)) {
                std::printf("SKIP %s (could not make it)\n", f.file);
                continue;
            }
            const QFileInfo info(in);
            const QString out = work.filePath(info.completeBaseName() + "_compressed."
                                              + Containers::outputSuffix(info.suffix()));
            CompressJob job{ffmpeg, in, out, Quality::Standard, available};
            const Run run = compress(job);
            const bool ok = run.result.outcome == CompressResult::Succeeded;
            std::printf("     %s -> %s via %s%s\n", f.file, qPrintable(QFileInfo(out).fileName()),
                        ok ? qPrintable(Encoders::label(run.result.encoder)) : "FAILED",
                        run.result.audioConverted ? " (audio -> AAC)" : "");
            if (!ok)
                std::printf("     %s\n", qPrintable(run.result.details.left(400).replace('\n', " / ")));
            check(ok, QString("%1: compressed").arg(f.file));
            check(ok && run.result.encoder == available.first(),
                  QString("%1: first-choice encoder used (no fallback)").arg(f.file));
            check(ok && decodes(ffmpeg, out), QString("%1: output decodes").arg(f.file));
            check(run.result.audioConverted == f.expectAacConversion,
                  QString("%1: audio %2").arg(f.file, f.expectAacConversion ? "converted" : "copied"));
            check(run.lastPercent > 90, QString("%1: progress reached %2%").arg(f.file).arg(run.lastPercent));
        }
    } else {
        std::printf("SKIP source formats (no full ffmpeg given)\n");
    }

    std::printf("\n%s (%d failure(s))\n", g_failures ? "FAILED" : "ALL PASSED", g_failures);
    return g_failures ? 1 : 0;
}
