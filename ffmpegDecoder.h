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
    explicit FfmpegDecoder(const QUrl& url, QObject* parent = nullptr);
    ~FfmpegDecoder() override;

    void requestStop();
    QImage getLastImg();

    bool requestRecordingStart(const QString& path);
    void requestRecordingStop();

signals:
    void errorOcc(const QString& message);

    void recordingStarted(const QString& path);
    void recordingFinished(const QString& path, bool saved, const QString& error);

protected:
    void run() override;

    QMutex m_recordingMutex;

    QString m_recordingStartPath;
    bool m_recordingStopRequested = false;
    bool m_recordingAvailable = false;
    bool m_recordingBusy = false;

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
