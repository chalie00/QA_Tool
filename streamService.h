#ifndef STREAMSERVICE_H
#define STREAMSERVICE_H

#pragma once

#include "videoWidget.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>

class FfmpegDecoder;
class VideoWidget;

class StreamService : public QObject {
    Q_OBJECT

public:
    explicit StreamService(QObject* parent = nullptr);
    ~StreamService() override;

    void setVideoOut(VideoWidget* videoWidget);

    void play(const QUrl& url);
    void stop();

    bool startRecording(const QString& path);
    void stopRecording();

signals:
    void errorOccurred(const QString& message);
    void recordingStarted(const QString& path);
    void recordingFinished(const QString& path, bool saved, const QString& error);

private:
    QPointer<VideoWidget> m_videoWidget;
    QPointer<FfmpegDecoder> m_decoder;

    QList<FfmpegDecoder*> m_decoders;
    QTimer m_displayTimer;

    QPointer<FfmpegDecoder> m_recordingDecoder;
};

#endif  // STREAMSERVICE_H