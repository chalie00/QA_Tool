#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "commandService.h"
#include "streamService.h"
#include "videoWidget.h"

#include <QDir>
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
#include <QTimer>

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

// Main 창 FirstResponse가 아니거나, 숨김, 종료 시 Lens Stop
bool MainWindow::event(QEvent* event) {
    if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide || event->type() == QEvent::Close) {
        stopLens();
    }
    return QMainWindow::event(event);
}

void MainWindow::setupConnections() {
    connect(ui->combo_Model, &QComboBox::activated, this, [this](int) { showSelectedModel(); });
    connect(ui->buttonConnect, &QPushButton::clicked, this, &MainWindow::connectSelectedModel);

    connect(ui->buttonRefreshCameraInfo, &QPushButton::clicked, this, &MainWindow::requestCameraInfo);
    connect(ui->buttonToggleCameraInfo, &QPushButton::toggled, this, [this](bool expanded) {
        ui->cameraInfoGroup->setVisible(expanded);
        ui->buttonToggleCameraInfo->setText(expanded ? tr("Hide Camera Data ▼") : tr("Show Camera Data ▲"));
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
        const bool queued = m_cmdService->sendPacket(Tsm::request(Tsm::LensQuery::Limit));
        qInfo() << "LensLimit request queued:" << queued;
        ui->logTextEdit->appendPlainText(queryLensPosSpd ? "Lens Position Query: TX queued (CMD 0x7200)"
                                                         : "Lens Position Query: Failed");
        ui->buttonRefreshCameraInfo->setEnabled(true);
        requestCameraInfo();
        requestImageConfiguration();
    });

    connect(m_cmdService, &CommandService::frameReceived, this, [this](const Tsm::Frame& frame) {
        const auto command = static_cast<Tsm::Command>(frame.command);
        switch (command) {
            case Tsm::Command::Status:
                updateCameraInfo(frame);
                if (m_waitBoot && frame.byte(0, 0) == 1) {
                    m_waitBoot = false;
                    requestCameraInfo();
                    requestImageConfiguration();
                }
                break;
            case Tsm::Command::LensPosition:
                updateLensPosition(frame);
                break;
            case Tsm::Command::LensLimit:
                updateLensLimit(frame);
                break;
            case Tsm::Command::ImageSettings1:
            case Tsm::Command::ImageSettings2:
                updateImageConfiguration(frame);
                break;
            default:
                updateCameraInfo(frame);
                break;
        }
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

        if (m_reConnect) {
            m_reConnect = false;
            QTimer::singleShot(5000, this, [this] {
                if (!m_cmdService->isConnected()) {
                    connectSelectedModel();
                }
            });
        }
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

    //*************************************************Camera Function *************************************************
    lensFunctionControl();
    camFunctionControl();
}

void MainWindow::stopLens() {
    if (!m_activeLensButton) return;
    m_activeLensButton = nullptr;
    if (m_cmdService && m_cmdService->isConnected()) {
        if (m_cmdService->sendPacket(Tsm::lensControl(Tsm::LensAction::Stop, m_zoomSpd, m_focusSpd)))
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
    if (item == m_models.constEnd()) return;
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
    if (method == "serial") m_cmdService->connectSerial(comPort);
    else m_cmdService->connectTcp(ip, static_cast<quint16>(port));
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

void MainWindow::captureSoftware() {
    const QString fileName = "SW_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz") + ".png";
    const QString path = QDir(m_paths.captureDir()).filePath(fileName);
    const QPixmap img = grab();

    if (img.isNull() || !img.save(path, "PNG")) {
        QMessageBox::warning(this, tr("Capture"), tr("Failed to SW capture").arg(path));
        return;
    }
    ui->logTextEdit->appendPlainText("SW capture saved" + path);
}

void MainWindow::captureStream() {
    if (!m_videoWidget) return;
    const QImage img = m_videoWidget->currentFrame();

    if (img.isNull()) {
        QMessageBox::information(this, tr("Capture"), tr("Capture fram is empty."));
        return;
    }
    const QString fileName = "Stream_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz") + ".png";
    const QString path = QDir(m_paths.captureDir()).filePath(fileName);
    if (!img.save(path, "PNG")) {
        QMessageBox::warning(this, tr("Capture"), tr("Failed to Stream Capture").arg(path));
        return;
    }
    ui->logTextEdit->appendPlainText("Stream capture saved" + path);
}