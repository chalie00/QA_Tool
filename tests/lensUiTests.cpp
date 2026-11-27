#include "mainwindow.h"
#include "commandService.h"
#include "config.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEvent>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHostAddress>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <cstdio>
#include <cstdlib>
#include <functional>

static int checks = 0;
static void require(bool condition, const char* message)
{
    ++checks;
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", message);
        std::exit(1);
    }
}
static bool until(const std::function<bool()>& condition)
{
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < 3000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
    return condition();
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    // The offscreen platform on Windows does not enumerate native UI fonts.
    const QDir fonts(QDir(qEnvironmentVariable("WINDIR", "C:/Windows")).filePath("Fonts"));
    QFontDatabase::addApplicationFont(fonts.filePath("malgun.ttf"));
    QFontDatabase::addApplicationFont(fonts.filePath("segoeui.ttf"));
    QCoreApplication::setApplicationName("TestToolLensUiTests");
    QCoreApplication::setOrganizationName("TestToolTests");
    QStandardPaths::setTestModeEnabled(true);

    QTcpServer server;
    require(server.listen(QHostAddress::LocalHost, 0), "local server listening");
    const QString path = QDir(QCoreApplication::applicationDirPath()).filePath("Data/Config/models.json");
    ModelConfig model;
    model.ip = "127.0.0.1";
    model.portNo = QString::number(server.serverPort());
    model.id.clear();
    model.pw.clear();
    model.rtspUrl = "rtsp://{ip}:1/test"; // local-only, no physical camera
    QMap<QString, ModelConfig> models;
    models.insert("Local Test", model);
    QString error;
    require(Config(path).saveJson(models, &error), "isolated test config saved");

    MainWindow window;
    auto* group = window.findChild<QGroupBox*>("lensControlGroup");
    auto* connectButton = window.findChild<QPushButton*>("buttonConnect");
    auto* service = window.findChild<CommandService*>();
    require(group && connectButton && service, "UI and service constructed");
    require(!group->isEnabled(), "lens controls initially disabled");
    require(!service->isConnected() && !server.hasPendingConnections(), "no startup CMD connection");
    auto* port = window.findChild<QLineEdit*>("edit_port");
    port->setText("invalid");
    connectButton->click();
    require(!group->isEnabled() && connectButton->isEnabled(), "invalid endpoint keeps controls disabled");
    port->setText(model.portNo);
    connectButton->click();
    require(!group->isEnabled(), "lens controls disabled while connecting");
    require(until([&] { return group->isEnabled() && server.hasPendingConnections(); }), "Connect enables lens controls");
    auto* peer = server.nextPendingConnection();
    require(peer->bytesAvailable() == 0, "Connect sends no movement command");
    require(group->grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("lens-controls.png")),
            "lens control preview rendered");

    const auto takeAction = [&](quint32 action) {
        require(until([&] { return peer->bytesAvailable() >= Tsm::PacketSize; }), "lens packet arrives");
        const QByteArray bytes = peer->read(Tsm::PacketSize);
        Tsm::Frame frame;
        require(Tsm::decode(bytes, frame), "lens packet checksum valid");
        require(frame.command == 0x0201 && frame.source == 0 && frame.destination == 1, "lens command and direction");
        require(frame.data[0] == action && frame.data[1] == 0x02020000
                && frame.data[2] == 0 && frame.data[3] == 0, "lens action/speed/reserved fields");
    };
    const char* names[] = {"buttonZoomIn", "buttonZoomOut", "buttonFocusFar", "buttonFocusNear"};
    for (int i = 0; i < 4; ++i) {
        auto* button = window.findChild<QPushButton*>(names[i]);
        require(button && button->isEnabled(), "button enabled after Connect");
        require(QMetaObject::invokeMethod(button, "pressed", Qt::DirectConnection), "press signal delivered");
        takeAction(i + 1);
        require(QMetaObject::invokeMethod(button, "released", Qt::DirectConnection), "release signal delivered");
        takeAction(0);
    }
    auto* zoomIn = window.findChild<QPushButton*>(names[0]);
    auto* zoomOut = window.findChild<QPushButton*>(names[1]);
    QMetaObject::invokeMethod(zoomIn, "pressed", Qt::DirectConnection);
    takeAction(1);
    QMetaObject::invokeMethod(zoomOut, "pressed", Qt::DirectConnection);
    QMetaObject::invokeMethod(zoomOut, "released", Qt::DirectConnection);
    QMetaObject::invokeMethod(zoomIn, "released", Qt::DirectConnection);
    takeAction(0); // overlapping press/release must not override or stop the active button

    QMetaObject::invokeMethod(zoomIn, "pressed", Qt::DirectConnection);
    takeAction(1);
    QEvent deactivate(QEvent::WindowDeactivate);
    QCoreApplication::sendEvent(&window, &deactivate);
    takeAction(0);

    connectButton->click();
    require(!service->isConnected() && !group->isEnabled(), "Disconnect disables controls");
    connectButton->click();
    require(until([&] { return group->isEnabled() && server.hasPendingConnections(); }), "reconnect works");
    peer = server.nextPendingConnection();
    QMetaObject::invokeMethod(zoomIn, "pressed", Qt::DirectConnection);
    takeAction(1);
    window.findChild<QComboBox*>("combo_Model")->setCurrentIndex(-1);
    require(!service->isConnected() && !group->isEnabled(), "clearing selection stops lens and disables controls");
    // Returning to a profile must leave the connection closed until Connect.
    window.findChild<QComboBox*>("combo_Model")->setCurrentIndex(0);
    require(!service->isConnected() && !group->isEnabled(), "model change disables controls");
    require(until([&] { return peer->bytesAvailable() >= Tsm::PacketSize; }), "Stop transmitted before model disconnect");
    takeAction(0);

    std::fprintf(stdout, "PASS: %d UI checks (local TCP, four lens buttons, Stop, disconnect/reconnect)\n", checks);
    return 0;
}
