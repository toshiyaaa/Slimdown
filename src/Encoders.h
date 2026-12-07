// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// Order is the automatic preference order.
enum class Encoder { Nvidia, Intel, Amd, Cpu };

enum class Quality { High, Standard, Small };

namespace Encoders {

const QList<Encoder>& all();
QString label(Encoder encoder);          // e.g. "NVIDIA (NVENC)"
QString ffmpegName(Encoder encoder);     // e.g. "h264_nvenc"
QString qualityLabel(Quality quality);

// Video encoder options for one output. The quality value is the same on
// every encoder (CRF / CQ / ICQ / QP), so the result is comparable whichever
// GPU ends up doing the work.
QStringList videoArgs(Encoder encoder, Quality quality);

} // namespace Encoders
