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
#include <QTimer>
#include <QDateTime>
#include <QDir>
#include <QUuid>
#include <QResizeEvent>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow) {
    ui->setupUi(this);

    QString err;
    if (!m_paths.init(&err)) {
        QMessageBox::critical(this, "Directory Creation Error", err);
        ui->buttonConnect->setEnabled(false);
        return;
    }

    allUI_Init();
    initStreaming();
    setupConnections();

    updateMinMaxWinSize();

    m_responsiveUiReady = true;
    // 초기 레이아웃 배치가 끝난 뒤 한 번 검사
    QTimer::singleShot(0, this, &MainWindow::updateCameraPanelVisibility);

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
void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    if (!m_responsiveUiReady) return;
    // 크기 변경에 따른 레이아웃 배치가 반영된 뒤 검사
    QTimer::singleShot(0, this, &MainWindow::updateCameraPanelVisibility);
}

void MainWindow::updateCameraPanelVisibility() {
    if (!m_responsiveUiReady) return;

    constexpr int safetyMargin = 12;
    constexpr int restoreMargin = 24;
    const bool currentlyShown = !ui->rightPanel->isHidden();

    // 숨겨진 패널을 다시 표시할 때는 추가 여유 확보
    const int margin = safetyMargin + (currentlyShown ? 0 : restoreMargin);
    // 레이아웃 여백
    const QMargins leftMargins = ui->verticalLayout->contentsMargins();
    const QMargins outerMargins = ui->horizontalLayout->contentsMargins();
    // 영상과 하단 UI를 표시하는 데 필요한 왼쪽 최소 폭
    const int leftWidth = qMax(ui->horizontalLayout_8->minimumSize().width(), ui->frameVideo->minimumWidth()) +
                          leftMargins.left() + leftMargins.right();
    // 오른쪽 패널의 최소 폭과 높이를 한 번에 계산
    const QSize rightMinimum = ui->rightPanel->minimumSizeHint().expandedTo(ui->rightPanel->minimumSize());
    // 오른쪽 패널까지 표시하는 데 필요한 전체 크기
    const QSize requiredSize(leftWidth + rightMinimum.width() + qMax(0, ui->horizontalLayout->spacing()) + outerMargins.left() +
                                 outerMargins.right() + margin,
                             rightMinimum.height() + outerMargins.top() + outerMargins.bottom() + margin);

    const QSize availableSize = ui->centralwidget->contentsRect().size();
    const bool shouldShow = availableSize.width() >= requiredSize.width() && availableSize.height() >= requiredSize.height();

    // 표시 상태가 달라질 때만 변경
    if (shouldShow != currentlyShown) {
        ui->rightPanel->setVisible(shouldShow);
    }
}

void MainWindow::setupConnections() {
    connect(ui->combo_Model, &QComboBox::activated, this, [this](int) { showSelectedModel(); });
    connect(ui->buttonConnect, &QPushButton::clicked, this, &MainWindow::connectSelectedModel);

    connect(ui->buttonRefreshCameraInfo, &QPushButton::clicked, this, &MainWindow::requestCameraInfo);
    connect(ui->buttonToggleCameraInfo, &QPushButton::toggled, this, [this](bool expanded) {
        ui->cameraInfoGroup->setVisible(expanded);
        ui->buttonToggleCameraInfo->setText(expanded ? tr("Hide Camera Data ▼") : tr("Show Camera Data ▲"));
    });

    //*************************************************Recording****************************************************
    connect(m_streamService, &StreamService::recordingStarted, this, [this](const QString& path) {
        if (!m_recordingStopping) m_BtnRecording->setText("Stop REC");

        ui->logTextEdit->appendPlainText("Recording started: " + path);
    });

    connect(m_streamService, &StreamService::recordingFinished, this,
            [this](const QString& path, bool saved, const QString& error) {
                m_recordingRequested = false;
                m_recordingStopping = false;

                m_BtnRecording->setText("Recording");
                m_BtnRecording->setEnabled(true);

                if (!error.isEmpty()) {
                    ui->logTextEdit->appendPlainText("Recording error: " + error + "\nOutput path: " + path);
                } else if (saved) {
                    ui->logTextEdit->appendPlainText("Recording saved: " + path);
                } else {
                    ui->logTextEdit->appendPlainText("Recording cancelled before the first keyframe.");
                }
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

void MainWindow::toggleRecording() {
    if (!m_streamService || m_recordingStopping) return;

    if (m_recordingRequested) {
        m_recordingStopping = true;

        m_BtnRecording->setText("Saving...");
        m_BtnRecording->setEnabled(false);

        m_streamService->stopRecording();
        return;
    }

    const QString fileName = "REC_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz") + "_" +
                             QUuid::createUuid().toString(QUuid::WithoutBraces).left(8) + ".mkv";

    const QString path = QDir(m_paths.recDir()).filePath(fileName);

    if (!m_streamService->startRecording(path)) {
        QMessageBox::information(this, tr("Recording"), tr("영상이 준비되지 않았거나 녹화 종료 처리 중입니다."));
        return;
    }

    m_recordingRequested = true;
    m_BtnRecording->setText("Cancel REC");
}

void MainWindow::initStreaming() {
    // 영상 표시 영역
    auto* videoLayout = new QVBoxLayout(ui->frameVideo);
    videoLayout->setContentsMargins(0, 0, 0, 0);
    videoLayout->setSpacing(0);

    m_videoWidget = new VideoWidget(ui->frameVideo);
    videoLayout->addWidget(m_videoWidget);

    // 영상 수신 서비스
    m_streamService = new StreamService(this);
    m_streamService->setVideoOut(m_videoWidget);

    // 카메라 명령 통신 서비스
    m_cmdService = new CommandService(this);
}

void MainWindow::updateMinMaxWinSize() {
    if (QLayout* mainLayout = layout()) {
        mainLayout->activate();
    }

    // 영상과 하단 UI가 요구하는 왼쪽 최소 크기
    const QSize leftMinimum = ui->leftPanel->minimumSizeHint().expandedTo(ui->leftPanel->minimumSize());
    const QMargins margins = ui->horizontalLayout->contentsMargins();
    // 메뉴·상태 표시줄 등 중앙 영역 바깥의 높이
    const int extraHeight = qMax(0, minimumSizeHint().height() - ui->centralwidget->minimumSizeHint().height());
    const QSize extraSize(margins.left() + margins.right(), margins.top() + margins.bottom() + extraHeight);
    // 오른쪽 패널은 자동으로 숨길 수 있으므로 제외
    setMinimumSize(leftMinimum + extraSize);
}