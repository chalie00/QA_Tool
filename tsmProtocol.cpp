#include "tsmProtocol.h"
#include <QtEndian>

namespace Tsm {
namespace {
bool fail(QString* error, const QString& text) {
    if (error) *error = text;
    return false;
}
quint32 pack(quint8 a, quint8 b, quint8 c = 0, quint8 d = 0) {
    return (quint32(a) << 24) | (quint32(b) << 16) | (quint32(c) << 8) | d;
}
}  // namespace

quint8 Frame::byte(int word, int index) const {
    Q_ASSERT(word >= 0 && word < 4 && index >= 0 && index < 4);
    return quint8(data.at(word) >> (24 - 8 * index));
}
quint16 Frame::half(int word, int index) const {
    Q_ASSERT(word >= 0 && word < 4 && index >= 0 && index < 2);
    return quint16(data.at(word) >> (16 - 16 * index));
}
qint16 Frame::signedHalf(int word, int index) const {
    const quint16 value = half(word, index);
    return qint16(value <= 0x7fff ? qint32(value) : qint32(value) - 0x10000);
}
qint64 Frame::signedWord(int word) const {
    const quint32 value = data.at(word);
    return value <= 0x7fffffffU ? qint64(value) : qint64(value) - 0x100000000LL;
}
quint8 checksum(const QByteArray& packet) {
    Q_ASSERT(packet.size() == PacketSize);
    quint8 sum = 0;
    for (int i = 1; i < PacketSize - 1; ++i)
        sum = quint8(sum + quint8(packet.at(i)));
    return sum;
}
QByteArray encode(const Frame& frame) {
    QByteArray result(PacketSize, '\0');
    result[0] = '$';
    result[1] = char(frame.source);
    result[2] = char(frame.destination);
    qToBigEndian(frame.command, result.data() + 3);
    for (int i = 0; i < 4; ++i)
        qToBigEndian(frame.data[i], result.data() + 5 + i * 4);
    result[21] = char(checksum(result));
    return result;
}
bool decode(const QByteArray& packet, Frame& frame, QString* error) {
    if (error) error->clear();
    if (packet.size() != PacketSize) return fail(error, QStringLiteral("Packet must be 22 bytes"));
    if (packet[0] != '$') return fail(error, QStringLiteral("Invalid header"));
    const quint8 source = quint8(packet[1]);
    const quint8 destination = quint8(packet[2]);
    if (!((source == 0 && destination == 1) || (source == 1 && destination == 0)))
        return fail(error, QStringLiteral("Invalid source/destination"));
    if (quint8(packet[21]) != checksum(packet)) return fail(error, QStringLiteral("Invalid checksum"));
    Frame decoded;
    decoded.source = source;
    decoded.destination = destination;
    decoded.command = qFromBigEndian<quint16>(packet.constData() + 3);
    for (int i = 0; i < 4; ++i)
        decoded.data[i] = qFromBigEndian<quint32>(packet.constData() + 5 + i * 4);
    frame = decoded;
    return true;
}
QByteArray command(Command cmd, const std::array<quint32, 4>& data) {
    Frame frame;
    frame.command = quint16(cmd);
    frame.data = data;
    return encode(frame);
}
QByteArray request(GeneralQuery query) {
    if (quint32(query) > 6) return {};
    return command(Command::GeneralRequest, {quint32(query), 0, 0, 0});
}
QByteArray request(LensQuery query) {
    if (quint32(query) > 3) return {};
    return command(Command::LensRequest, {quint32(query), 0, 0, 0});
}
QByteArray request(ImageQuery query) {
    if (query != ImageQuery::All && query != ImageQuery::Configuration1 && query != ImageQuery::Configuration2) return {};
    return command(Command::ImageRequest, {quint32(query), 0, 0, 0});
}
QByteArray request(FactoryQuery query) {
    if (quint32(query) > 4) return {};
    return command(Command::FactoryRequest, {quint32(query), 0, 0, 0});
}
QByteArray saveParameters(SaveAction action) {
    if (quint32(action) < 1 || quint32(action) > 3) return {};
    return command(Command::SaveParameters, {quint32(action), 0, 0, 0});
}
QByteArray lensControl(LensAction action, quint8 zoomSpeed, quint8 focusSpeed, quint16 magnificationTenths, quint16 zoomPosition,
                       quint16 focusPosition) {
    if (quint32(action) > 10 || zoomSpeed > 4 || focusSpeed > 4) return {};
    return command(Command::LensControl, {quint32(action), pack(zoomSpeed, focusSpeed) | magnificationTenths,
                                          (quint32(zoomPosition) << 16) | focusPosition, 0});
}
QByteArray lensConfiguration(quint8 autofocusMode, quint8 infinityFocus) {
    if (autofocusMode > 2 || infinityFocus > 2) return {};
    return command(Command::LensConfiguration, {pack(autofocusMode, infinityFocus), 0, 0, 0});
}
QByteArray calibrateImage() {
    return command(Command::ImageControl, {1, 0, 0, 0});
}
QByteArray imageConfiguration(const ImageConfiguration& s) {
    if (s.digitalStabilizer > 2) return {};
    if (s.calibrationMode > 3 || s.mirrorFlip > 4 || s.palette > 7 ||
        (s.intervalSeconds && (s.intervalSeconds < 30 || s.intervalSeconds > 1800)) ||
        (s.digitalZoomTenths && (s.digitalZoomTenths < 10 || s.digitalZoomTenths > 80)))
        return {};
    for (int value : {s.brightness, s.contrast, s.gamma, s.detail, s.noise2d, s.noise3d})
        if (value < -1 || value > 10) return {};
    return command(Command::ImageConfiguration1,
                   {pack(s.calibrationMode, 0) | s.intervalSeconds,
                    pack(s.mirrorFlip, s.palette, quint8(s.brightness + 1), quint8(s.contrast + 1)),
                    pack(quint8(s.gamma + 1), quint8(s.detail + 1), quint8(s.noise2d + 1), quint8(s.noise3d + 1)),
                    pack(s.digitalZoomTenths, s.digitalStabilizer)});
}
QByteArray agcConfiguration(quint8 mode) {
    if (mode > 7) return {};
    return command(Command::ImageConfiguration2, {pack(mode, 0), 0, 0, 0});
}
QByteArray deadPixelControl(DeadPixelAction action, quint16 x, quint16 y) {
    if (quint32(action) < 1 || quint32(action) > 11) return {};
    return command(Command::DeadPixelControl, {quint32(action), (quint32(x) << 16) | y, 0, 0});
}
QByteArray nucControl(NucAction action) {
    if (quint32(action) < 1 || quint32(action) > 6) return {};
    return command(Command::NucControl, {quint32(action), 0, 0, 0});
}
QString processingResultText(quint32 result) {
    switch (result) {
        case 0:
            return QStringLiteral("OK");
        case 1:
            return QStringLiteral("Invalid checksum");
        case 2:
            return QStringLiteral("Invalid command");
        case 3:
            return QStringLiteral("Invalid DATA part");
        default:
            return QStringLiteral("Unknown result (%1)").arg(result);
    }
}
QVector<Frame> PacketParser::feed(const QByteArray& bytes, QStringList* errors) {
    m_buffer += bytes;
    QVector<Frame> frames;
    while (!m_buffer.isEmpty()) {
        const qsizetype header = m_buffer.indexOf('$');
        if (header < 0) {
            if (errors) errors->append(QStringLiteral("Discarded bytes without header"));
            m_buffer.clear();
            break;
        }
        if (header > 0) {
            if (errors) errors->append(QStringLiteral("Discarded bytes before header"));
            m_buffer.remove(0, header);
        }
        if (m_buffer.size() < PacketSize) break;
        Frame frame;
        QString error;
        if (!decode(m_buffer.first(PacketSize), frame, &error)) {
            if (errors) errors->append(error);
            m_buffer.remove(0, 1);
            continue;
        }
        frames.append(frame);
        m_buffer.remove(0, PacketSize);
    }
    return frames;
}
}  // namespace Tsm
