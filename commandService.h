#ifndef COMMANDSERVICE_H
#define COMMANDSERVICE_H

#include "tsmProtocol.h"

#include <QObject>
#include <QTimer>

class QIODevice;
class QTcpSocket;
class QSerialPort;

class CommandService : public QObject
{
    Q_OBJECT
public:
    explicit CommandService(QObject *parent = nullptr);
    void connectTcp(const QString &host, quint16 port = Tsm::TcpPort);
    bool connectSerial(const QString &portName); // 57600, 8N1, no flow control
    void disconnectDevice();
    bool isConnected() const;

    // true = accepted into local TX queue, NOT camera acknowledgement.
    // Pass a packet made by Tsm::request/lensControl/imageConfiguration/command.
    bool sendPacket(const QByteArray &packet);
    bool sendCommand(Tsm::Command command, const std::array<quint32, 4> &data = {});

signals:
    void connected();
    void disconnected();
    void packetQueued(const QByteArray &packet);
    void frameReceived(const Tsm::Frame &frame);
    // 0x8001 only. Query data and unsolicited reports arrive via frameReceived.
    void commandResult(quint32 receivedCommand, quint32 result);
    void protocolError(const QString &message);
    void transportError(const QString &message);

private:
    void receive(QIODevice *device);
    void flushPending();
    void clearBuffers();

    QTcpSocket *m_tcp = nullptr;
    QSerialPort *m_serial = nullptr;
    QIODevice *m_device = nullptr;
    Tsm::PacketParser m_parser;
    QByteArray m_pending;
    bool m_flushing = false;

    QTimer m_connectTimer;
};
#endif
