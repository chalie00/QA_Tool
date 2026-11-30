#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "commandService.h"
#include "streamService.h"

#include "videoWidget.h"

#include <QDebug>
#include <QLayout>
#include <QLineEdit>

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

    ui_init();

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

bool MainWindow::event(QEvent* event) {
    if (event->type() == QEvent::WindowDeactivate
        || event->type() == QEvent::Hide
        || event->type() == QEvent::Close) {
        stopLens();
    }
    return QMainWindow::event(event);
}

void MainWindow::setupConnections() {
    connect(ui->buttonConnect, &QPushButton::clicked,
            this, &MainWindow::connectSelectedModel);
    connect(ui->combo_Model, &QComboBox::currentIndexChanged,
            this, [this](int) { showSelectedModel(); });

    connect(m_cmdService, &CommandService::connected, this, [this] {
        ui->lensControlGroup->setEnabled(true);
        ui->buttonConnect->setEnabled(true);
        ui->buttonConnect->setText("Disconnect");
        ui->logTextEdit->appendPlainText("CMD connected.1");
    });
    connect(m_cmdService, &CommandService::disconnected, this, [this] {
        m_activeLensButton = nullptr;
        ui->lensControlGroup->setEnabled(false);
        ui->buttonConnect->setEnabled(true);
        ui->buttonConnect->setText("Connect");
        ui->logTextEdit->appendPlainText("CMD disconnected.");
    });
    connect(m_cmdService, &CommandService::transportError, this, [this](const QString& error) {
        ui->logTextEdit->appendPlainText("CMD error: " + error);
        if (!m_cmdService->isConnected()) {
            m_activeLensButton = nullptr;
            ui->lensControlGroup->setEnabled(false);
            ui->buttonConnect->setEnabled(true);
            ui->buttonConnect->setText("Connect");
        }
    });
    connect(m_cmdService, &CommandService::protocolError, this, [this](const QString& error) {
        ui->logTextEdit->appendPlainText("CMD packet error: " + error);
    });
    connect(m_cmdService, &CommandService::commandResult, this,
            [this](quint32 command, quint32 result) {
        ui->logTextEdit->appendPlainText(
            QString("CMD 0x%1: %2").arg(command, 4, 16, QChar('0'))
                .arg(Tsm::processingResultText(result)));
    });
    connect(m_streamService, &StreamService::errorOccurred, this, [this](const QString& error) {
        ui->logTextEdit->appendPlainText("RTSP error: " + error);
    });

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
        connect(button, &QPushButton::released, this, [this, button] {
            if (m_activeLensButton == button)
                stopLens();
        });
    };
    bindLensButton(ui->buttonZoomIn, Tsm::LensAction::ZoomNarrow);
    bindLensButton(ui->buttonZoomOut, Tsm::LensAction::ZoomWide);
    bindLensButton(ui->buttonFocusFar, Tsm::LensAction::FocusFar);
    bindLensButton(ui->buttonFocusNear, Tsm::LensAction::FocusNear);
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
    if ((method != "tcp" && method != "serial")
        || (method == "tcp" && (ip.isEmpty() || !portOk || port < 1 || port > 65535))
        || (method == "serial" && comPort.isEmpty())) {
        ui->logTextEdit->appendPlainText("Check the CMD transport, IP, TCP port and COM port.");
        return;
    }
    QString address = model.rtspUrl;
    address.replace("{ip}", ip);
    QUrl url(address);
    if (!url.isValid() || url.scheme().compare("rtsp", Qt::CaseInsensitive) != 0
        || url.host().isEmpty() || !url.userInfo().isEmpty()) {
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

void MainWindow::ui_init() {
    // TODO Implement comboBox for Tcp/Serial
    int monitor_w = QApplication::primaryScreen()->availableGeometry().width();
    int monitor_h = QApplication::primaryScreen()->availableGeometry().height();
    int oper_m_w = 1920 < monitor_w ? 1920 : monitor_w;
    int oper_m_h = 1080 < monitor_h ? 1080 : monitor_h;
    setFixedSize(oper_m_w, oper_m_h);

    // Set Layout Margin
    const auto layouts = findChildren<QLayout*>();
    for (QLayout* layout : layouts) {
        layout->setContentsMargins(3, 3, 3, 3);
        layout->setSpacing(4);
    }
    ui->verticalLayout->setAlignment(Qt::AlignTop);

    if (QLayout* layout = ui->centralwidget->layout()) {
        layout->setContentsMargins(1, 1, 1, 1);
    }

    // Set QlineEdit
    const auto settiongG_qLines = ui->settingsGroup->findChildren<QLineEdit*>();
    for (QLineEdit* edit : settiongG_qLines) {
        edit->setFixedWidth(120);
    }

    // Align the text in hte Model Combo box
    ui->combo_Model->setEditable(true);
    ui->combo_Model->setFixedSize(100, 30);
    ui->combo_Model->lineEdit()->setReadOnly(true);
    ui->combo_Model->lineEdit()->setAlignment(Qt::AlignCenter);
    ui->combo_Model->setCompleter(nullptr);
    for (int i = 0; i < ui->combo_Model->count(); i++) {
        ui->combo_Model->setItemData(i, Qt::AlignCenter, Qt::TextAlignmentRole);
    }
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

void MainWindow::showSelectedModel() {
    const QString name = ui->combo_Model->currentData().toString();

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
