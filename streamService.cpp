#include "streamService.h"

#include <QMediaPlayer>
#include <QVideoWidget>
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#include <QPlaybackOptions>
#endif

StreamService::StreamService(QObject *parent)
    : QObject(parent)
    , m_player(new QMediaPlayer(this))
{
    connect(m_player,
            &QMediaPlayer::errorOccurred,
            this,
            [this](QMediaPlayer::Error, const QString &messase) { emit errorOccurred(messase); });
}

void StreamService::setVideoOut(QVideoWidget *videoWiget)
{
    m_player->setVideoOutput(videoWiget);
}

void StreamService::play(const QUrl &url)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    // Apply before setSource(): live camera control favors fresh frames over buffering.
    QPlaybackOptions options;
    if (url.scheme().compare(QStringLiteral("rtsp"), Qt::CaseInsensitive) == 0
        || url.scheme().compare(QStringLiteral("rtsps"), Qt::CaseInsensitive) == 0) {
        options.setPlaybackIntent(QPlaybackOptions::PlaybackIntent::LowLatencyStreaming);
    }
    m_player->setPlaybackOptions(options);
#endif
    m_player->setSource(url);
    m_player->play();
}

void StreamService::stop()
{
    m_player->stop();
}
