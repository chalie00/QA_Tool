#include "streamService.h"

#include "ffmpegDecoder.h"
#include "videoWidget.h"

StreamService::StreamService(QObject* parent) : QObject(parent) {
    m_displayTimer.setInterval(16);
    connect(&m_displayTimer, &QTimer::timeout, this, [this] {
        if (!m_videoWidget || !m_decoder) return;
        const QImage img = m_decoder->getLastImg();
        if (!img.isNull()) m_videoWidget->setFrame(img);
    });
}
StreamService::~StreamService() {
    m_displayTimer.stop();

    for (auto& decoder : m_decoders) {
        disconnect(decoder, nullptr, this, nullptr);
        decoder->requestStop();
    }

    for (auto* decoder : m_decoders) {
        decoder->wait();
        delete decoder;
    }
    m_decoders.clear();
    m_decoder = nullptr;
}

void StreamService::setVideoOut(VideoWidget* videoWidget) {
    m_videoWidget = videoWidget;
}

void StreamService::play(const QUrl& url) {
    stop();
    if (!url.isValid() || url.scheme().compare(QStringLiteral("rtsp"), Qt::CaseInsensitive) != 0 || url.host().isEmpty()) {
        emit errorOccurred("Check the RTSP URL");
        return;
    }

    auto* decoder = new FfmpegDecoder(url, this);
    m_decoders.append(decoder);
    m_decoder = decoder;

    connect(
        decoder, &FfmpegDecoder::errorOcc, this,
        [this, decoder](const QString& message) {
            if (m_decoder.data() == decoder) emit errorOccurred(message);
        },
        Qt::QueuedConnection);

    connect(
        decoder, &QThread::finished, this,
        [this, decoder] {
            m_decoders.removeOne(decoder);

            if (m_decoder.data() == decoder) {
                m_displayTimer.stop();
                m_decoder = nullptr;
            }
            decoder->deleteLater();
        },
        Qt::QueuedConnection);

    connect(
        decoder, &FfmpegDecoder::recordingStarted, this,
        [this, decoder](const QString& path) {
            if (m_recordingDecoder.data() == decoder) emit recordingStarted(path);
        },
        Qt::QueuedConnection);
    connect(
        decoder, &FfmpegDecoder::recordingFinished, this,
        [this, decoder](const QString& path, bool saved, const QString& error) {
            if (m_recordingDecoder.data() != decoder) return;
            m_recordingDecoder = nullptr;
            emit recordingFinished(path, saved, error);
        },
        Qt::QueuedConnection);

    m_displayTimer.start();
    decoder->start();
}

void StreamService::stop() {
    m_displayTimer.stop();
    m_decoder = nullptr;

    for (auto* decoder : m_decoders) {
        decoder->requestStop();
    }
    if (m_videoWidget) m_videoWidget->clearFrame();
}
bool StreamService::startRecording(const QString& path) {
    if (!m_decoder || m_recordingDecoder) return false;
    if (!m_decoder->requestRecordingStart(path)) return false;
    m_recordingDecoder = m_decoder;
    return true;
}

void StreamService::stopRecording() {
    if (m_recordingDecoder) m_recordingDecoder->requestStop();
}
