// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>
#include <QStringList>

namespace Containers {

// File extension (lower case, no dot) for the compressed file: the source's
// own when that container can hold H.264, otherwise "mp4" (e.g. WebM).
QString outputSuffix(const QString& inputSuffix);

// Whether every audio stream (ffmpeg codec names) can be copied as is into
// the container. When not, Slimdown converts the audio to AAC.
bool canCopyAudio(const QString& outputSuffix, const QStringList& audioCodecs);

} // namespace Containers
