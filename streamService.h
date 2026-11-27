#ifndef STREAMSERVICE_H
#define STREAMSERVICE_H

#endif // STREAMSERVICE_H

#include <QObject>
#include <QString>
#include <QUrl>

#include <QFileDialog>
#include <QImage>
#include <QMessageBox>
#include <QVideoFrame>
#include <QVideoSink>

class QMediaPlayer;
class QVideoWidget;

class StreamService : public QObject
{
    Q_OBJECT

public:
    explicit StreamService(QObject *parent = nullptr);

    void setVideoOut(QVideoWidget *videoWiget);

    void play(const QUrl &url);
    void stop();

signals:
    void errorOccurred(const QString &message);

private:
    QMediaPlayer *m_player = nullptr;
};
