#include "commandService.h"

#include <utility>
#include <QSerialPort>
#include <QTcpSocket>
#include <QVariant>
#include <QScopedValueRollback>

CommandService::CommandService(QObject *parent)
    : QObject(parent), m_tcp(new QTcpSocket(this)), m_serial(new QSerialPort(this))
{
    qRegisterMetaType<Tsm::Frame>();
    connect(m_tcp, &QTcpSocket::connected, this, [this] {
        m_tcp->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        emit connected();
    });
    connect(m_tcp, &QTcpSocket::disconnected, this, [this] {
        if (m_device != m_tcp) return;
        m_device = nullptr;
        clearBuffers();
        emit disconnected();
    });
    connect(m_tcp, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (m_device == m_tcp) emit transportError(m_tcp->errorString());
    });
    connect(m_serial, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (m_device != m_serial || error == QSerialPort::NoError) return;
        emit transportError(m_serial->errorString());
        if (error == QSerialPort::ResourceError || error == QSerialPort::ReadError
            || error == QSerialPort::WriteError) disconnectDevice();
    });
    for (QIODevice *device : {static_cast<QIODevice *>(m_tcp), static_cast<QIODevice *>(m_serial)}) {
        connect(device, &QIODevice::readyRead, this, [this, device] { receive(device); });
        connect(device, &QIODevice::bytesWritten, this, [this, device](qint64) {
            if (m_device == device) flushPending();
        });
    }
}

void CommandService::connectTcp(const QString &host, quint16 port)
{
    const QString add = host.trimmed();
    disconnectDevice();
    if (add.isEmpty() || port == 0) {
        emit transportError(QStringLiteral("Host and a nonzero port are required"));
        return;
    }
    m_device = m_tcp;
    m_tcp->connectToHost(add, port);
}

bool CommandService::connectSerial(const QString &portName)
{
    const QString com_port = portName.trimmed();
    disconnectDevice();
    if (com_port.isEmpty()) {
        emit transportError(QStringLiteral("Serial port name is required"));
        return false;
    }
    m_serial->setPortName(com_port);
    if (!m_serial->setBaudRate(57600) || !m_serial->setDataBits(QSerialPort::Data8)
        || !m_serial->setParity(QSerialPort::NoParity)
        || !m_serial->setStopBits(QSerialPort::OneStop)
        || !m_serial->setFlowControl(QSerialPort::NoFlowControl)) {
        emit transportError(m_serial->errorString());
        return false;
    }

    if (!m_serial->open(QIODevice::ReadWrite)) {
        emit transportError(m_serial->errorString());
        return false;
    }
    m_device = m_serial;
    emit connected();
    return true;
}

void CommandService::clearBuffers()
{
    m_parser.clear();
    m_pending.clear();
}

void CommandService::disconnectDevice()
{
    const bool wasConnected = isConnected();
    m_device = nullptr;
    m_tcp->abort();
    if (m_serial->isOpen()) m_serial->close();
    clearBuffers();
    if (wasConnected) emit disconnected();
}

bool CommandService::isConnected() const
{
    return (m_device == m_tcp && m_tcp->state() == QAbstractSocket::ConnectedState)
        || (m_device == m_serial && m_serial->isOpen());
}

bool CommandService::sendCommand(Tsm::Command command, const std::array<quint32, 4> &data)
{
    return sendPacket(Tsm::command(command, data));
}

bool CommandService::sendPacket(const QByteArray &packet)
{
    Tsm::Frame frame;
    QString error;
    if (!Tsm::decode(packet, frame, &error) || frame.source != 0 || frame.destination != 1) {
        emit protocolError(error.isEmpty() ? QStringLiteral("Expected a host-to-camera packet") : error);
        return false;
    }
    if (!isConnected()) {
        emit transportError(QStringLiteral("Command connection is not open"));
        return false;
    }
    constexpr qint64 maxQueuedBytes = 64 * 1024;
    if (m_pending.size() + m_device->bytesToWrite() + packet.size() > maxQueuedBytes) {
        emit transportError(QStringLiteral("Transmit queue is full"));
        return false;
    }
    m_pending += packet;
    flushPending();
    if (!isConnected()) return false;
    // Push accepted bytes to the OS without waiting, including a final Stop
    // before the UI switches models or closes the connection.
    if (m_device == m_tcp) m_tcp->flush();
    else if (m_device == m_serial) m_serial->flush();
    if (!isConnected()) return false;
    emit packetQueued(packet);
    return true;
}

void CommandService::flushPending()
{
    if (m_flushing) return;
    QScopedValueRollback<bool> guard(m_flushing, true);
    while (isConnected() && !m_pending.isEmpty()) {
        QIODevice *device = m_device;
        const qint64 count = device->write(m_pending);
        if (m_device != device || !isConnected()) return;
        if (count < 0) {
            emit transportError(device->errorString());
            disconnectDevice();
            return;
        }
        if (count == 0) break;
        m_pending.remove(0, count);
    }
}

void CommandService::receive(QIODevice *device)
{
    if (m_device != device) return;
    QStringList errors;
    const auto frames = m_parser.feed(device->readAll(), &errors);
    for (const QString& error : std::as_const(errors)) {
        emit protocolError(error);
    }
    for (const Tsm::Frame &frame : frames) {
        if (m_device != device)
            break;
        if (frame.source != 1 || frame.destination != 0) {
            emit protocolError(QStringLiteral("Discarded a host-direction frame on RX"));
            continue;
        }
        emit frameReceived(frame);
        if (frame.command == quint16(Tsm::Command::ProcessingResult))
            emit commandResult(frame.data[0], frame.data[1]);
    }
}
