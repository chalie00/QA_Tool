#pragma once

#include "Lib/FFmpeg/FFmpeg-release-7.1/msvc/ffmpeg-lgpl/include/libavcodec/codec_par.h"
#include "Lib/FFmpeg/FFmpeg-release-7.1/msvc/ffmpeg-lgpl/include/libavutil/rational.h"

#include <QMutex>
#include <QString>
#include <QThread>
#include <QWaitCondition>

#include <deque>

extern "C" {
#include <libavcodec/codec_par.h>
#include <libavcodec/packet.h>
#include <libavutil/rational.h>
}

class StreamRecoder final : public QThread {
    Q_OBJECT
public:
    explicit StreamRecoder(QObject* parent = nullptr);
    ~StreamRecoder();

    // Decoder Thread에서 호출
    bool begin(const QString& path, const AVCodecParameters* parameters, AVRational inputTimeBase, QString* error);

    // 패킷을 복제하여 큐에 넣는다. 원래 패킷의 소유권은 가져오지 않는다.
    bool enqueue(const AVPacket* packet);

    // 새피킷 접수를 중단하며, 이미 접수된 패킷은 저장한 뒤 종료
    void finish();

signals:
    void recordingStarted(const QString& path);
    void recordingFinished(const QString& path, bool saved, const QString& error);

protected:
    void run() override;

private:
    void cleanQueueLocked();

    static constexpr qint64 MaxQueueBytes = 32LL * 1024 * 1024;
    static constexpr size_t MaxQueuePackets = 512;

    QMutex m_mutex;
    QWaitCondition m_available;
    std::deque<AVPacket> m_queue;

    qint64 m_queueBytes = 0;
    bool m_accepting = false;
    bool m_stopping = false;
    QString m_queueError;

    QString m_path;
    AVCodecParameters* m_parameters = nullptr;
    AVRational m_inputTimeBase{0, 1};
};