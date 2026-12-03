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
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTreeWidget>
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

    window.setFixedSize(1920, 1080);
    window.show();
    QCoreApplication::processEvents();
    auto* posLabel = group->findChild<QLabel*>("lblZoom");
    auto* posEdit = group->findChild<QLineEdit*>("editZoomPos");
    auto* zoomInButton = group->findChild<QPushButton*>("btnZoomIn");
    auto* zoomOutButton = group->findChild<QPushButton*>("btnZoomOut");
    auto* focusFarButton = group->findChild<QPushButton*>("btnFocusFar");
    auto* focusNearButton = group->findChild<QPushButton*>("btnFocusNear");
    require(posLabel && posEdit && zoomInButton && zoomOutButton
                && focusFarButton && focusNearButton, "code-created lens controls present");
    require(!group->layout(), "lens controls use manual coordinates");
    require(posEdit->x() > posLabel->geometry().right()
                && posEdit->y() == posLabel->y(), "position field is beside its label");
    const auto groupBounds = [group](QWidget* widget) {
        return QRect(widget->mapTo(group, QPoint()), widget->size());
    };
    auto* ptz = group->findChild<QWidget*>("ptzPanel");
    require(ptz, "PTZ panel present");
    for (const char* path : {":/icons/up.svg", ":/icons/down.svg",
                             ":/icons/left.svg", ":/icons/right.svg"}) {
        QSvgRenderer renderer{QString::fromLatin1(path)};
        require(renderer.isValid(), "direction SVG resource loads");
        auto* direction = ptz->findChild<QPushButton*>(QString::fromLatin1(path));
        require(direction && !direction->icon().pixmap(32, 32).isNull(),
                "direction button icon renders");
        require(ptz->rect().contains(direction->geometry()), "direction button fits PTZ panel");
    }
    auto* spdEdit = group->findChild<QLineEdit*>("editZoomSpd");
    auto* focusPosEdit = group->findChild<QLineEdit*>("editFocusPos");
    auto* focusSpdEdit = group->findChild<QLineEdit*>("editFocusSpd");
    auto* posHeader = group->findChild<QLabel*>("lblLensPos");
    auto* spdHeader = group->findChild<QLabel*>("lblLensSpd");
    require(spdEdit && focusPosEdit && focusSpdEdit && posHeader && spdHeader,
            "position/speed table has two headers and four fields");
    require(posEdit->x() == focusPosEdit->x() && spdEdit->x() == focusSpdEdit->x()
                && posHeader->x() == posEdit->x() && spdHeader->x() == spdEdit->x()
                && posHeader->y() < posEdit->y() && focusPosEdit->y() > posEdit->y()
                && posEdit->y() == spdEdit->y() && focusPosEdit->y() == focusSpdEdit->y(),
            "Zoom/Focus fields align beneath shared Pos/Spd headers");
    require(groupBounds(posLabel).left() > ptz->geometry().right()
                && zoomInButton->y() > ptz->geometry().bottom(),
            "table is right of PTZ and movement buttons stay below PTZ");
    require(group->contentsRect().contains(zoomInButton->geometry())
                && group->contentsRect().contains(focusNearButton->geometry()),
            "lens controls fit within group content area");
    const QSize originalGroupSize = group->size();
    const int originalButtonWidth = zoomInButton->width();
    const int originalRightX = zoomOutButton->x();
    group->resize(originalGroupSize.width() + 80, originalGroupSize.height());
    require(zoomInButton->width() == originalButtonWidth
                && zoomOutButton->x() == originalRightX
                && group->contentsRect().contains(focusNearButton->geometry()),
            "resizing preserves compact adjacent button pairs");
    group->resize(originalGroupSize);

    QWidget* controls[] = {
        zoomInButton, zoomOutButton, focusFarButton, focusNearButton,
        posLabel, posEdit,
        posHeader, spdEdit,
        group->findChild<QLabel*>("lblFocus"), focusPosEdit,
        spdHeader, focusSpdEdit
    };
    auto* video = window.findChild<QWidget*>("frameVideo");
    auto* log = window.findChild<QWidget*>("logTextEdit");
    auto* leftPanel = window.findChild<QWidget*>("leftPanel");
    auto* rightPanel = window.findChild<QWidget*>("rightPanel");
    auto* settings = window.findChild<QGroupBox*>("settingsGroup");
    auto* infoGroup = window.findChild<QGroupBox*>("cameraInfoGroup");
    auto* infoTree = window.findChild<QTreeWidget*>("cameraInfoTree");
    auto* refreshInfo = window.findChild<QPushButton*>("buttonRefreshCameraInfo");
    auto* toggleInfo = window.findChild<QPushButton*>("buttonToggleCameraInfo");
    require(settings && infoGroup && infoTree && refreshInfo && infoTree->topLevelItemCount() == 6,
            "camera data panel has all six general reply categories");
    require(!refreshInfo->isEnabled(), "camera data refresh disabled before connection");
    require(toggleInfo && toggleInfo->isChecked() && infoGroup->isVisible(),
            "camera data starts expanded with bottom toggle available");
    require(video && log && leftPanel && rightPanel && leftPanel->layout()
                && window.centralWidget()->layout(), "outer layout chain installed on parent widgets");
    const auto boundsIn = [](QWidget* widget, QWidget* ancestor) {
        return QRect(widget->mapTo(ancestor, QPoint()), widget->size());
    };
    for (const QSize size : {QSize(1280, 720), QSize(1920, 1080)}) {
        window.setFixedSize(size);
        QCoreApplication::processEvents();
        require(settings->y() <= 6 && infoGroup->y() > settings->geometry().bottom()
                    && rightPanel->rect().contains(infoGroup->geometry()),
                "Camera/Model stays at top and Camera Data stays below without clipping");
        require(toggleInfo->isVisible() && toggleInfo->y() > infoGroup->geometry().bottom()
                    && rightPanel->rect().contains(toggleInfo->geometry()),
                "toggle stays below camera data within the right panel");
        toggleInfo->click();
        QCoreApplication::processEvents();
        require(!infoGroup->isVisible() && toggleInfo->isVisible()
                    && toggleInfo->text().contains("Show") && settings->y() <= 6,
                "collapsing hides data, keeps bottom toggle visible and settings at top");
        toggleInfo->click();
        QCoreApplication::processEvents();
        require(infoGroup->isVisible() && toggleInfo->text().contains("Hide"),
                "bottom toggle restores camera data");
        require(boundsIn(video, leftPanel).bottom() < boundsIn(group, leftPanel).top()
                    && boundsIn(video, leftPanel).bottom() < boundsIn(log, leftPanel).top(),
                "video stays above both bottom controls at different window sizes");
        require(!boundsIn(log, leftPanel).intersects(boundsIn(group, leftPanel)),
                "log and lens group stay beside each other without overlap");
        require(group->contentsRect().contains(ptz->geometry()), "PTZ panel fits within group");
        require(zoomOutButton->x() - (zoomInButton->x() + zoomInButton->width()) == 4
                    && focusNearButton->x() - (focusFarButton->x() + focusFarButton->width()) == 4,
                "Zoom and Focus button pairs keep a four-pixel gap");
        require(window.centralWidget()->rect().contains(leftPanel->geometry())
                    && window.centralWidget()->rect().contains(rightPanel->geometry())
                    && !leftPanel->geometry().intersects(rightPanel->geometry()),
                "left and right panels fit within the central widget");
        for (int i = 0; i < 12; ++i) {
            require(controls[i] && group->contentsRect().contains(groupBounds(controls[i])),
                    "every lens control fits within the group");
            require(!ptz->geometry().intersects(groupBounds(controls[i])),
                    "PTZ panel does not overlap lens controls");
            for (int j = 0; j < i; ++j) {
                require(!groupBounds(controls[i]).intersects(groupBounds(controls[j])),
                        "lens buttons, labels and fields do not overlap");
            }
        }
    }
    require(window.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("window-layout.png")),
            "full window layout preview rendered");

    auto* port = window.findChild<QLineEdit*>("edit_port");
    port->setText("invalid");
    connectButton->click();
    require(!group->isEnabled() && connectButton->isEnabled(), "invalid endpoint keeps controls disabled");
    port->setText(model.portNo);
    connectButton->click();
    require(!group->isEnabled(), "lens controls disabled while connecting");
    require(until([&] { return group->isEnabled() && server.hasPendingConnections(); }), "Connect enables lens controls");
    auto* peer = server.nextPendingConnection();
    const auto takeInitialQueries = [&] {
        require(until([&] { return peer->bytesAvailable() >= 2 * Tsm::PacketSize; }),
                "Connect requests lens position and all general camera data");
        Tsm::Frame lensQuery, generalQuery;
        require(Tsm::decode(peer->read(Tsm::PacketSize), lensQuery)
                    && Tsm::decode(peer->read(Tsm::PacketSize), generalQuery), "startup queries decode");
        require(lensQuery.command == 0x7200 && lensQuery.data[0] == 2
                    && generalQuery.command == 0x7100 && generalQuery.data[0] == 0,
                "startup requests query status without sending movement commands");
    };
    takeInitialQueries();
    require(refreshInfo->isEnabled(), "camera data refresh enabled after connection");

    QByteArray replies;
    const auto addReply = [&](Tsm::Command command, const std::array<quint32, 4>& data) {
        Tsm::Frame frame;
        frame.source = 1;
        frame.destination = 0;
        frame.command = quint16(command);
        frame.data = data;
        replies += Tsm::encode(frame);
    };
    addReply(Tsm::Command::Alarm, {0x00010001, 0x01000000, 0, 0});
    addReply(Tsm::Command::Status, {0x01000101, 0x00010000, 0, 0});
    addReply(Tsm::Command::Temperature,
             {(quint32(quint16(qint16(-1234))) << 16) | 2500, quint32(3150) << 16, 0, 0});
    addReply(Tsm::Command::Identification, {1, 2, 0, 0});
    addReply(Tsm::Command::Version1, {0x100a, 0x20261120, 0x120b, 0x20261202});
    addReply(Tsm::Command::Version2, {0x2001, 0x20261121, 0, 0});
    addReply(Tsm::Command::LensPosition, {0x02030000, 0, (quint32(9194) << 16) | 8349, 0});
    peer->write(replies);
    peer->flush();
    require(until([&] { return infoTree->topLevelItem(5)->text(1).contains("2.00.1")
                              && posEdit->text() == "9194"; }),
            "general and lens replies update independently through real RX parser");
    require(infoTree->topLevelItem(0)->text(1).contains("Lens: Fault")
                && infoTree->topLevelItem(0)->text(1).contains("AF: Unavailable")
                && infoTree->topLevelItem(1)->text(1).contains("Lens: Moving"),
            "alarm and status fields decoded by ICD byte offsets");
    require(infoTree->topLevelItem(2)->text(1).contains("-12.34")
                && infoTree->topLevelItem(2)->text(1).contains("25.00")
                && infoTree->topLevelItem(2)->text(1).contains("31.50"),
            "signed system/detector/lens temperatures decoded in hundredths");
    require(infoTree->topLevelItem(3)->text(1).contains("WN2 640")
                && infoTree->topLevelItem(3)->text(1).contains("H5187A")
                && infoTree->topLevelItem(4)->text(1).contains("1.00.a / 2026-11-20")
                && infoTree->topLevelItem(4)->text(1).contains("1.20.b / 2026-12-02"),
            "detector/lens IDs and hex-encoded firmware versions/dates decoded");
    require(spdEdit->text() == "2" && focusPosEdit->text() == "8349" && focusSpdEdit->text() == "3",
            "existing position and speed updates remain functional");
    const QString currentTemperature = infoTree->topLevelItem(2)->text(1);
    toggleInfo->click();
    peer->write(replies);
    peer->flush();
    QCoreApplication::processEvents();
    require(!infoGroup->isVisible() && service->isConnected()
                && infoTree->topLevelItem(2)->text(1) == currentTemperature,
            "hiding camera data preserves readings and command connection");
    require(window.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("camera-data-collapsed.png")),
            "collapsed panel preview rendered");
    toggleInfo->click();
    QCoreApplication::processEvents();
    refreshInfo->click();
    require(until([&] { return peer->bytesAvailable() >= Tsm::PacketSize; }), "Refresh requests camera data");
    Tsm::Frame refreshQuery;
    require(Tsm::decode(peer->read(Tsm::PacketSize), refreshQuery)
                && refreshQuery.command == 0x7100 && refreshQuery.data[0] == 0,
            "Refresh sends read-only GeneralQuery::All");
    peer->write(replies);
    peer->flush();
    auto* infoState = window.findChild<QLabel*>("cameraInfoStateLabel");
    require(until([&] { return infoState && infoState->text().startsWith("Updated"); }),
            "Refresh response replaces requested status with update time");
    require(window.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("camera-data-layout.png")),
            "camera data layout preview rendered from simulated camera replies");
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
    const char* names[] = {"btnZoomIn", "btnZoomOut", "btnFocusFar", "btnFocusNear"};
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
    require(!refreshInfo->isEnabled() && infoTree->topLevelItem(2)->text(1) == "-",
            "Disconnect clears stale camera readings and disables refresh");
    connectButton->click();
    require(until([&] { return group->isEnabled() && server.hasPendingConnections(); }), "reconnect works");
    peer = server.nextPendingConnection();
    takeInitialQueries();
    QMetaObject::invokeMethod(zoomIn, "pressed", Qt::DirectConnection);
    takeAction(1);
    auto* modelCombo = window.findChild<QComboBox*>("combo_Model");
    modelCombo->setCurrentIndex(-1);
    QMetaObject::invokeMethod(modelCombo, "activated", Qt::DirectConnection, Q_ARG(int, -1));
    require(!service->isConnected() && !group->isEnabled(), "clearing selection stops lens and disables controls");
    // Returning to a profile must leave the connection closed until Connect.
    window.findChild<QComboBox*>("combo_Model")->setCurrentIndex(0);
    require(!service->isConnected() && !group->isEnabled(), "model change disables controls");
    require(until([&] { return peer->bytesAvailable() >= Tsm::PacketSize; }), "Stop transmitted before model disconnect");
    takeAction(0);

    std::fprintf(stdout, "PASS: %d UI checks (local TCP, four lens buttons, Stop, disconnect/reconnect)\n", checks);
    return 0;
}
