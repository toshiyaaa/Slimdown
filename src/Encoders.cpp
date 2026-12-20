// SPDX-License-Identifier: GPL-3.0-only
#include "Encoders.h"

namespace Encoders {

const QList<Encoder>& all()
{
#if defined(_M_ARM64)
    // Windows ARM64 has no Intel or AMD GPU drivers.
    static const QList<Encoder> list{Encoder::Nvidia, Encoder::Cpu};
#else
    static const QList<Encoder> list{Encoder::Nvidia, Encoder::Intel, Encoder::Amd, Encoder::Cpu};
#endif
    return list;
}

QString label(Encoder encoder)
{
    switch (encoder) {
    case Encoder::Nvidia: return QStringLiteral("NVIDIA (NVENC)");
    case Encoder::Intel:  return QStringLiteral("Intel (Quick Sync)");
    case Encoder::Amd:    return QStringLiteral("AMD (AMF)");
    case Encoder::Cpu:    return QStringLiteral("CPU (x264)");
    }
    return {};
}

QString ffmpegName(Encoder encoder)
{
    switch (encoder) {
    case Encoder::Nvidia: return QStringLiteral("h264_nvenc");
    case Encoder::Intel:  return QStringLiteral("h264_qsv");
    case Encoder::Amd:    return QStringLiteral("h264_amf");
    case Encoder::Cpu:    return QStringLiteral("libx264");
    }
    return {};
}

QString qualityLabel(Quality quality)
{
    switch (quality) {
    case Quality::High:     return QStringLiteral("高画質（ファイルは大きめ）");
    case Quality::Standard: return QStringLiteral("標準（おすすめ）");
    case Quality::Small:    return QStringLiteral("小さめ（画質は控えめ）");
    }
    return {};
}

static int qualityValue(Quality quality)
{
    switch (quality) {
    case Quality::High:     return 20;
    case Quality::Standard: return 23;
    case Quality::Small:    return 28;
    }
    return 23;
}

QStringList videoArgs(Encoder encoder, Quality quality)
{
    const QString q = QString::number(qualityValue(quality));
    switch (encoder) {
    // GPU H.264 encoders take 8-bit 4:2:0 only: nv12 lets ffmpeg convert
    // 10-bit / 4:2:2 sources (HEVC 10-bit, ProRes, ...) instead of failing.
    case Encoder::Nvidia:
        // Constant-quality VBR with no bitrate target, like CRF.
        return {"-c:v", "h264_nvenc", "-preset", "p4", "-tune", "hq",
                "-rc", "vbr", "-cq", q, "-b:v", "0", "-pix_fmt", "nv12"};
    case Encoder::Intel:
        // ICQ: global_quality without a bitrate.
        return {"-c:v", "h264_qsv", "-preset", "faster", "-global_quality", q, "-pix_fmt", "nv12"};
    case Encoder::Amd:
        return {"-c:v", "h264_amf", "-quality", "balanced", "-rc", "cqp",
                "-qp_i", q, "-qp_p", q, "-qp_b", q, "-pix_fmt", "nv12"};
    case Encoder::Cpu:
        // yuv420p keeps 10-bit / 4:2:2 sources playable everywhere.
        return {"-c:v", "libx264", "-preset", "veryfast", "-crf", q, "-pix_fmt", "yuv420p"};
    }
    return {};
}

} // namespace Encoders
