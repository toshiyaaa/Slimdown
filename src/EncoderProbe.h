// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QList>
#include <QObject>

#include "Encoders.h"

// Finds out which encoders really work on this PC by encoding a few frames of
// a test picture with each one (all in parallel, normally well under a second).
class EncoderProbe : public QObject
{
    Q_OBJECT
public:
    explicit EncoderProbe(QString ffmpeg, QObject* parent = nullptr);
    void start();

signals:
    void finished(const QList<Encoder>& available);

private:
    void done(Encoder encoder, bool ok);

    QString m_ffmpeg;
    int m_pending = 0;
    QList<Encoder> m_ok;
};
