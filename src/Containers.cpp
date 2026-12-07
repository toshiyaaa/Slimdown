// SPDX-License-Identifier: GPL-3.0-only
#include "Containers.h"

#include <QSet>

namespace Containers {

namespace {

enum class Kind { Mp4, Mov, Mkv, Avi, Ts, Asf, Flv, Unknown };

Kind kindOf(const QString& suffix)
{
    const QString s = suffix.toLower();
    if (s == "mp4" || s == "m4v" || s == "3gp")
        return Kind::Mp4;
    if (s == "mov")
        return Kind::Mov;
    if (s == "mkv")
        return Kind::Mkv;
    if (s == "avi")
        return Kind::Avi;
    if (s == "ts" || s == "mts" || s == "m2ts")
        return Kind::Ts;
    if (s == "wmv" || s == "asf")
        return Kind::Asf;
    if (s == "flv")
        return Kind::Flv;
    return Kind::Unknown;
}

bool allowed(Kind kind, const QString& codec)
{
    static const QSet<QString> mp4{"aac", "mp3", "mp2", "ac3", "eac3", "alac", "opus", "flac"};
    switch (kind) {
    case Kind::Mp4:
        return mp4.contains(codec);
    case Kind::Mov:
        return mp4.contains(codec) || codec.startsWith("pcm_");
    case Kind::Mkv:
        return true;
    case Kind::Avi:
        return QSet<QString>{"mp3", "mp2", "ac3", "aac"}.contains(codec) || codec.startsWith("pcm_");
    case Kind::Ts:
        return QSet<QString>{"aac", "mp3", "mp2", "ac3", "eac3", "opus"}.contains(codec);
    case Kind::Asf:
        return QSet<QString>{"wmav1", "wmav2", "wmapro", "mp3", "aac", "ac3"}.contains(codec);
    case Kind::Flv:
        return QSet<QString>{"aac", "mp3"}.contains(codec);
    case Kind::Unknown:
        return false;
    }
    return false;
}

} // namespace

QString outputSuffix(const QString& inputSuffix)
{
    return kindOf(inputSuffix) == Kind::Unknown ? QStringLiteral("mp4") : inputSuffix.toLower();
}

bool canCopyAudio(const QString& outputSuffix, const QStringList& audioCodecs)
{
    const Kind kind = kindOf(outputSuffix);
    for (const QString& codec : audioCodecs)
        if (!allowed(kind, codec))
            return false;
    return true;
}

} // namespace Containers
