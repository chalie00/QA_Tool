#ifndef TSMPROTOCOL_H
#define TSMPROTOCOL_H

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>
#include <array>

// TSM-R1M ICD v0.5 (2026-11-11), sections 2 and 3.
namespace Tsm {
constexpr int PacketSize = 22;
constexpr quint16 TcpPort = 31000;

enum class Command : quint16 {
    SaveParameters = 0x0101,
    LensControl = 0x0201, LensConfiguration = 0x0203,
    ImageControl = 0x0301, ImageConfiguration1 = 0x0302,
    ImageConfiguration2 = 0x0303,
    DeadPixelControl = 0x0401, NucControl = 0x0501,
    FactoryControl = 0x0A01, FactoryIdentification = 0x0A02,
    FactoryLimit = 0x0A03, FactoryVideo = 0x0A04,
    GeneralRequest = 0x7100, Alarm = 0x7101, Status = 0x7102,
    Temperature = 0x7103, Identification = 0x7104,
    Version1 = 0x7105, Version2 = 0x7106,
    LensRequest = 0x7200, LensLimit = 0x7201,
    LensPosition = 0x7202, LensSettings = 0x7203,
    ImageRequest = 0x7300, ImageSettings1 = 0x7302,
    ImageSettings2 = 0x7303, DeadPixelPosition = 0x7405,
    FactoryRequest = 0x7A00, FactoryInformation = 0x7A01,
    FactoryIds = 0x7A02, FactoryLimits = 0x7A03,
    FactoryVideoSettings = 0x7A04, ProcessingResult = 0x8001
};

enum class GeneralQuery : quint32 {
    All, Alarm, Status, Temperature, Identification, Version1, Version2
};
enum class LensQuery : quint32 { All, Limit, Position, Configuration };
enum class ImageQuery : quint32 { All = 0, Configuration1 = 2, Configuration2 = 3 };
enum class FactoryQuery : quint32 { All, Information, Identification, Lens, Video };
enum class SaveAction : quint32 { Save = 1, Reboot, InitializeAndReboot };
enum class LensAction : quint32 {
    Stop, ZoomNarrow, ZoomWide, FocusFar, FocusNear, ZoomPosition,
    FocusPosition, ZoomAndFocusPosition, ZoomMagnification,
    Autofocus, InfinityFocusCalibration
};
enum class DeadPixelAction : quint32 {
    AutoCalibration = 1, CursorEnable, CursorDisable, SetPosition,
    GetPosition, SetDeadPixel, SetNonDeadPixel, Cancel, Save, Clear, Restore
};
enum class NucAction : quint32 { LowTemperature = 1, HighTemperature, Cancel, Save, Clear, Restore };

// DATA n[b] in the ICD: n is 1-based, b=0 is the first transmitted (MSB) byte.
// These accessors use a zero-based DATA index and byte index.
struct Frame {
    quint8 source = 0;
    quint8 destination = 1;
    quint16 command = 0;
    std::array<quint32, 4> data{};

    quint8 byte(int word, int index) const;
    quint16 half(int word, int index) const; // index 0=high, 1=low
    qint16 signedHalf(int word, int index) const;
    qint64 signedWord(int word) const;
};

// Values here are wire values unless explicitly described otherwise.
// Zero means "no change" for every configuration field below.
struct ImageConfiguration {
    quint8 calibrationMode = 0; // 1 manual, 2 auto, 3 interval
    quint16 intervalSeconds = 0; // 0 or 30..1800
    quint8 mirrorFlip = 0; // 1 off, 2 mirror, 3 flip, 4 both
    quint8 palette = 0; // 1 white hot .. 7 medical
    int brightness = -1; // -1 no change; UI values 0..10 encoded as 1..11
    int contrast = -1;
    int gamma = -1;
    int detail = -1;
    int noise2d = -1;
    int noise3d = -1;
    quint8 digitalZoomTenths = 0; // 0 or 10..80
    quint8 digitalStabilizer = 0; // 0 변경 없음, 1 OFF, 2 ON
};

quint8 checksum(const QByteArray &packet); // sum of offsets 1..20 modulo 256
QByteArray encode(const Frame &frame);
bool decode(const QByteArray &packet, Frame &frame, QString *error = nullptr);
QByteArray command(Command command, const std::array<quint32, 4> &data = {});
QByteArray request(GeneralQuery query);
QByteArray request(LensQuery query);
QByteArray request(ImageQuery query);
QByteArray request(FactoryQuery query);
QByteArray saveParameters(SaveAction action);
// magnification in tenths on TX; LensPosition reply uses hundredths (ICD pp18/20).
QByteArray lensControl(LensAction action, quint8 zoomSpeed = 2,
                       quint8 focusSpeed = 2, quint16 magnificationTenths = 0,
                       quint16 zoomPosition = 0, quint16 focusPosition = 0);
QByteArray lensConfiguration(quint8 autofocusMode, quint8 infinityFocus);
QByteArray calibrateImage();
QByteArray imageConfiguration(const ImageConfiguration &settings);
QByteArray agcConfiguration(quint8 mode); // 0 no change, 1..7; replies use 0..6
QByteArray deadPixelControl(DeadPixelAction action, quint16 x = 0, quint16 y = 0);
QByteArray nucControl(NucAction action);
QString processingResultText(quint32 result);

class PacketParser {
public:
    QVector<Frame> feed(const QByteArray &bytes, QStringList *errors = nullptr);
    void clear() { m_buffer.clear(); }
    qsizetype bufferedBytes() const { return m_buffer.size(); }
private:
    QByteArray m_buffer;
};
}

Q_DECLARE_METATYPE(Tsm::Frame)
#endif
