#ifndef TESTTOOL_FFMPEGDECODER_H
#define TESTTOOL_FFMPEGDECODER_H

#pragma once

#include <QImage>
#include <QMutex>
#include <QString>
#include <QThread>
#include <QUrl>

#include <atomic>

class FfmpegDecoder : public QThread {
    Q_OBJECT
public:
    explicit FfmpegDecoder(const QUrl& url, QObject *parent = nullptr);
    ~FfmpegDecoder() override;

    void requestStop();
    QImage getLastImg();

    signals:
    void errorOcc(const QString& message);

protected:
    void run() override;

private:
    static qint64 nowMs();
    static int interruptCall(void* opaque);

    void setDeadline(int millisecond);
    const QUrl m_url;

    std::atomic_bool m_stopRequest{false};
    std::atomic<qint64> m_deadlineMS{0};

    QMutex m_frameMutex;
    QImage m_lastFrame;
};

#endif  // TESTTOOL_FFMPEGDECODER_H
