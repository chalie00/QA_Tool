#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "commandService.h"
#include "streamService.h"
#include "videoWidget.h"

#include <QWidget>
#include <QLayout>
#include <QLineEdit>
#include <QGroupBox>
#include <QUrl>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QFileInfo>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QJsonObject>
#include <QEvent>
#include <QPushButton>


MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow) {
    ui->setupUi(this);

    QString err;
    if (!m_paths.init(&err)) {
        QMessageBox::critical(this, "Directory Creation Error", err);
        ui->buttonConnect->setEnabled(false);
        return;
    }

    allUI_Init();

    // TODO Implement a module for RTSP pre-configuration
    auto* videoLayout = new QVBoxLayout(ui->frameVideo);
    videoLayout->setContentsMargins(0, 0, 0, 0);

    m_videoWidget = new VideoWidget(ui->frameVideo);
    videoLayout->addWidget(m_videoWidget);

    m_streamService = new StreamService(this);
    m_streamService->setVideoOut(m_videoWidget);
    m_cmdService = new CommandService(this);

    setupConnections();

    // Load Json
    if (!loadInitConfig()) {
        ui->buttonConnect->setEnabled(false);
        return;
    }

    showSelectedModel();
}

MainWindow::~MainWindow() {
    delete m_streamService;
    m_streamService = nullptr;

    delete ui;
}

//Main 창 FirstResponse가 아니거나, 숨김, 종료 시 Lens Stop
bool MainWindow::event(QEvent* event) {
    if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide || event->type() == QEvent::Close) {
        stopLens();
    }
    return QMainWindow::event(event);
}

void MainWindow::setupConnections() {
    connect(ui->combo_Model, &QComboBox::activated, this, [this](int) { showSelectedModel(); });
    connect(ui->buttonConnect, &QPushButton::clicked, this, &MainWindow::connectSelectedModel);

    connect(ui->buttonRefreshCameraInfo, &QPushButton::clicked,
            this, &MainWindow::requestCameraInfo);
    connect(ui->buttonToggleCameraInfo, &QPushButton::toggled, this, [this](bool expanded) {
        ui->cameraInfoGroup->setVisible(expanded);
        ui->buttonToggleCameraInfo->setText(
            expanded ? tr("Hide Camera Data ▼") : tr("Show Camera Data ▲"));
    });

    //*************************************************CommandService****************************************************
    connect(m_cmdService, &CommandService::connected, this, [this] {
        ui->lensControlGroup->setEnabled(true);
        ui->buttonConnect->setEnabled(true);
        ui->buttonConnect->setText("Disconnect");
        ui->logTextEdit->appendPlainText("CMD connected.");

        // Lens Init Pos, SPD Query
        m_zoomPosEdit->clear();
        m_zoomSpdEdit->clear();
        m_focusPosEdit->clear();
        m_focusSpdEdit->clear();
        const bool queryLensPosSpd = m_cmdService->sendPacket(Tsm::request(Tsm::LensQuery::Position));

        ui->logTextEdit->appendPlainText(queryLensPosSpd ? "Lens Position Query: TX queued (CMD 0x7200)"
                                                         : "Lens Position Query: Failed");
        ui->buttonRefreshCameraInfo->setEnabled(true);
        requestCameraInfo();
    });

    connect(m_cmdService, &CommandService::frameReceived, this, [this](const Tsm::Frame& frame) {
        updateCameraInfo(frame);
        if (frame.command != static_cast<quint16>(Tsm::Command::LensPosition)) {
            return;
        }
        //Camera에서 수신 CMD 간격 확인
        // static QElapsedTimer rxTimer;
        //
        //     if (rxTimer.isValid()) {
        //       const qint64 interval = rxTimer.restart();
        //
        //       ui->logTextEdit->appendPlainText(
        //           QString("Lens RX interval: %1 ms / Zoom: %2")
        //               .arg(interval)
        //               .arg(frame.half(2, 0)));
        //   } else {
        //       rxTimer.start();
        //
        //       ui->logTextEdit->appendPlainText(
        //           "First Lens Position response received.");
        //   }

        const quint8 zoomSpd = frame.byte(0, 0);
        const quint8 focusSpd = frame.byte(0, 1);
        const quint16 zoomPos = frame.half(2, 0);
        const quint16 focusPos = frame.half(2, 1);

        m_zoomPosEdit->setText(QString::number(zoomPos));
        m_zoomSpdEdit->setText(QString::number(zoomSpd));
        m_focusPosEdit->setText(QString::number(focusPos));
        m_focusSpdEdit->setText(QString::number(focusSpd));
        // ui->logTextEdit->appendPlainText(
        //     QString("Lens RX: Zoom=%1, Speed=%2 / Focus=%3, Speed=%4").arg(zoomPos).arg(zoomSpd).arg(focusPos).arg(focusSpd));
    });
    connect(m_cmdService, &CommandService::disconnected, this, [this] {
        m_activeLensButton = nullptr;
        ui->lensControlGroup->setEnabled(false);
        ui->buttonConnect->setEnabled(true);
        ui->buttonConnect->setText("Connect");
        ui->logTextEdit->appendPlainText("CMD disconnected.");
        resetCamInfo();
    });
    connect(m_cmdService, &CommandService::transportError, this, [this](const QString& error) {
        ui->logTextEdit->appendPlainText("CMD error: " + error);
        if (!m_cmdService->isConnected()) {
            resetCamInfo();
            m_activeLensButton = nullptr;
            ui->lensControlGroup->setEnabled(false);
            ui->buttonConnect->setEnabled(true);
            ui->buttonConnect->setText("Connect");
        }
    });
    connect(m_cmdService, &CommandService::protocolError, this,
            [this](const QString& error) { ui->logTextEdit->appendPlainText("CMD packet error: " + error); });
    connect(m_cmdService, &CommandService::commandResult, this, [this](quint32 command, quint32 result) {
        ui->logTextEdit->appendPlainText(
            QString("CMD 0x%1: %2").arg(command, 4, 16, QChar('0')).arg(Tsm::processingResultText(result)));
    });
    connect(m_streamService, &StreamService::errorOccurred, this,
            [this](const QString& error) { ui->logTextEdit->appendPlainText("RTSP error: " + error); });


    //*************************************************PTZ Button ****************************************************
    const auto bindLensButton = [this](QPushButton* button, Tsm::LensAction action) {
        button->setAutoRepeat(false);
        connect(button, &QPushButton::pressed, this, [this, button, action] {
            // A second overlapping press must not override an active movement.
            if (!m_cmdService->isConnected() || m_activeLensButton)
                return;
            m_activeLensButton = button;
            if (!m_cmdService->sendPacket(Tsm::lensControl(action, 2, 2))) {
                m_activeLensButton = nullptr;
                return;
            }
            ui->logTextEdit->appendPlainText(button->text() + ": TX queued (CMD 0x0201)");
        });
        connect(button, &QPushButton::released, this, [this, button, action] {
            if (m_activeLensButton != button) return;
            if (action == Tsm::LensAction::Autofocus) {
                m_activeLensButton = nullptr;
                return;
            }
            stopLens();
        });
    };
    bindLensButton(m_buttonZoomIn, Tsm::LensAction::ZoomNarrow);
    bindLensButton(m_buttonZoomOut, Tsm::LensAction::ZoomWide);
    bindLensButton(m_buttonFocusFar, Tsm::LensAction::FocusFar);
    bindLensButton(m_buttonFocusNear, Tsm::LensAction::FocusNear);
    bindLensButton(m_buttonAutoFocus, Tsm::LensAction::Autofocus);

    //*************************************************Camera Function *************************************************
    camFunctionControl();
}

void MainWindow::stopLens() {
    if (!m_activeLensButton)
        return;
    m_activeLensButton = nullptr;
    if (m_cmdService && m_cmdService->isConnected()) {
        if (m_cmdService->sendPacket(Tsm::lensControl(Tsm::LensAction::Stop, 2, 2)))
            ui->logTextEdit->appendPlainText("Lens Stop: TX queued (CMD 0x0201)");
    }
}

void MainWindow::connectSelectedModel() {
    if (m_cmdService->isConnected()) {
        stopLens();
        m_cmdService->disconnectDevice();
        m_streamService->stop();
        return;
    }
    const auto item = m_models.constFind(ui->combo_Model->currentData().toString());
    if (item == m_models.constEnd())
        return;
    const ModelConfig& model = item.value();
    const QString ip = ui->edit_IP->text().trimmed();
    const QString method = model.transMeth.trimmed().toLower();
    bool portOk = false;
    const int port = ui->edit_port->text().toInt(&portOk);
    const QString comPort = ui->edit_ctl_port->text().trimmed();
    if ((method != "tcp" && method != "serial") || (method == "tcp" && (ip.isEmpty() || !portOk || port < 1 || port > 65535)) ||
        (method == "serial" && comPort.isEmpty())) {
        ui->logTextEdit->appendPlainText("Check the CMD transport, IP, TCP port and COM port.");
        return;
    }
    QString address = model.rtspUrl;
    address.replace("{ip}", ip);
    QUrl url(address);
    if (!url.isValid() || url.scheme().compare("rtsp", Qt::CaseInsensitive) != 0 || url.host().isEmpty() ||
        !url.userInfo().isEmpty()) {
        ui->logTextEdit->appendPlainText("Check the selected model's RTSP URL (credentials belong in ID/PW).");
        return;
    }
    url.setUserName(ui->edit_ID->text());
    url.setPassword(ui->edit_PW->text());
    ui->lensControlGroup->setEnabled(false);
    ui->buttonConnect->setEnabled(false);
    ui->logTextEdit->appendPlainText("Connecting RTSP and CMD via " + method + "...");
    m_streamService->play(url);
    if (method == "serial")
        m_cmdService->connectSerial(comPort);
    else
        m_cmdService->connectTcp(ip, static_cast<quint16>(port));
}

void MainWindow::showSelectedModel() {
    const QString name = ui->combo_Model->currentData().toString();
    resetCamInfo();

    stopLens();
    ui->lensControlGroup->setEnabled(false);
    ui->buttonConnect->setEnabled(true);
    ui->buttonConnect->setText("Connect");
    if (m_cmdService) {
        m_cmdService->disconnectDevice();
    }
    if (m_streamService) {
        m_streamService->stop();
    }

    const auto item = m_models.constFind(name);
    if (item == m_models.constEnd()) {
        return;
    }

    const ModelConfig& model = item.value();

    ui->edit_IP->setText(model.ip);
    ui->edit_ID->setText(model.id);
    ui->edit_PW->setText(model.pw);
    ui->edit_port->setText(model.portNo);
    ui->edit_ctl_port->setText(model.comPort);
}

bool MainWindow::loadInitConfig() {
    Config config(m_paths.configFile());
    QString err;

    if (QFileInfo::exists(m_paths.configFile())) {
        if (!config.loadJson(m_models, &err)) {
            QMessageBox::warning(this, "Failed to read setting", err);
            return false;
        }
    } else {
        QMap<QString, ModelConfig> defaults;
        ModelConfig defaultConfig;
        defaults.insert(defaultConfig.defaultModel, defaultConfig);

        if (!config.saveJson(defaults, &err)) {
            QMessageBox::warning(this, "Failed to create a default setting", err);
            return false;
        }
        m_models = defaults;
    }

    const QSignalBlocker blocker(ui->combo_Model);
    ui->combo_Model->clear();
    for (const QString& name : m_models.keys()) {
        ui->combo_Model->addItem(name, name);
    }
    return true;
}