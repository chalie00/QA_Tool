#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "commandService.h"
#include "tsmProtocol.h"

#include <QDebug>
#include <QComboBox>
#include <QPushButton>
#include <QAbstractButton>
#include <QLineEdit>
#include <QTimer>

void MainWindow::lensFunctionControl() {
    //*************************************************PTZ Button ****************************************************
    const auto bindLensButton = [this](QPushButton* button, Tsm::LensAction action) {
        button->setAutoRepeat(false);
        connect(button, &QPushButton::pressed, this, [this, button, action] {
            // A second overlapping press must not override an active movement.
            if (!m_cmdService->isConnected() || m_activeLensButton) return;
            m_activeLensButton = button;
            if (!m_cmdService->sendPacket(Tsm::lensControl(action, m_zoomSpd, m_focusSpd))) {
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

            // 버튼을 놓으면 현재 Zoom/Focus 위치 조회
            if (m_cmdService && m_cmdService->isConnected()) {
                m_cmdService->sendPacket(Tsm::request(Tsm::LensQuery::Position));
            }
        });
    };
    bindLensButton(m_BtnZoomIn, Tsm::LensAction::ZoomNarrow);
    bindLensButton(m_BtnZoomOut, Tsm::LensAction::ZoomWide);
    bindLensButton(m_BtnFocusFar, Tsm::LensAction::FocusFar);
    bindLensButton(m_BtnFocusNear, Tsm::LensAction::FocusNear);
    bindLensButton(m_BtnAutoFocus, Tsm::LensAction::Autofocus);

    // Zoom ,Focus Absolute Move Using the Enter
    enum class LensAct {
        ZoomPosition,
        FocusPosition,
        ZoomSpeed,
        FocusSpeed,
    };

    const auto bindEnter = [this](QLineEdit* edit, LensAct action) {
        connect(edit, &QLineEdit::returnPressed, this, [this, edit, action] {
            bool ok = false;
            const int value = edit->text().trimmed().toInt(&ok);
            if (!ok) return;
            QByteArray packet;
            switch (action) {
                case LensAct::ZoomSpeed:
                    if (value < 0 || value > 4) return;
                    m_zoomSpd = static_cast<quint8>(value);
                    // Absolute Move에 현재 위치 + Speed 값 전송
                    packet = Tsm::lensControl(Tsm::LensAction::ZoomPosition, m_zoomSpd, m_focusSpd, 0, m_currentZoomPos, 0);
                    break;
                case LensAct::FocusSpeed:
                    if (value < 0 || value > 4) return;
                    m_focusSpd = static_cast<quint8>(value);
                    // Absolute Move에 현재 위치 + Speed 값 전송
                    packet = Tsm::lensControl(Tsm::LensAction::FocusPosition, m_zoomSpd, m_focusSpd, 0, 0, m_currentFocusPos);
                    break;
                case LensAct::ZoomPosition:
                    if (value < 0 || value > 65535 || value < m_zoomMin || value > m_zoomMax) return;
                    packet =
                        Tsm::lensControl(Tsm::LensAction::ZoomPosition, m_zoomSpd, m_focusSpd, 0, static_cast<quint16>(value), 0);
                    break;

                case LensAct::FocusPosition:
                    if (value < 0 || value > 65535 || value < m_focusMin || value > m_focusMax) return;
                    packet = Tsm::lensControl(Tsm::LensAction::FocusPosition, m_zoomSpd, m_focusSpd, 0, 0,
                                              static_cast<quint16>(value));
                    break;
                default:
                    return;
            }
            if (!m_cmdService || !m_cmdService->isConnected()) return;
            if (m_cmdService->sendPacket(packet)) {
                // Enter 처리 완료: 이후 수신 위치를 표시하도록 허용
                edit->setModified(false);
                // 현재 위치 조회
                m_cmdService->sendPacket(Tsm::request(Tsm::LensQuery::Position));
            }
        });  // connect 종료
    };

    bindEnter(m_zoomSpdEdit, LensAct::ZoomSpeed);
    bindEnter(m_focusSpdEdit, LensAct::FocusSpeed);
    bindEnter(m_zoomPosEdit, LensAct::ZoomPosition);
    bindEnter(m_focusPosEdit, LensAct::FocusPosition);

    // D-Zoom
    const auto bindDigitalZoom = [this](QPushButton* button, int step) {
        connect(button, &QPushButton::clicked, this, [this, step] {
            if (!m_cmdService || !m_cmdService->isConnected()) return;
            const int next = qBound(10, m_digitalZoom + step, 80);
            if (next == m_digitalZoom) return;
            Tsm::ImageConfiguration settings;
            settings.digitalZoomTenths = static_cast<quint8>(next);
            if (m_cmdService->sendPacket(Tsm::imageConfiguration(settings))) {
                m_digitalZoom = next;
                m_dzoomEdit->setText(QString("X%1").arg(m_digitalZoom / 10.0));
                ui->logTextEdit->appendPlainText(QString("Digital Zoom: %1").arg(next));
            }
        });
    };

    bindDigitalZoom(m_BtnDZoomIn, 10);
    bindDigitalZoom(m_BtnDZoomOut, -10);
}

void MainWindow::camFunctionControl() {
    //************************************************* Cam Function **************************************************
    connect(m_calMode, &QComboBox::activated, this, [this](int index) { sendImageConfiguration(m_calMode, index); });
    connect(m_colorMode, &QComboBox::activated, this, [this](int index) { sendImageConfiguration(m_colorMode, index); });
    connect(m_mirrorBtn, &QAbstractButton::clicked, this,
            [this](bool checked) { sendImageConfiguration(m_mirrorBtn, checked ? 1 : 0); });
    connect(m_flipBtn, &QAbstractButton::clicked, this,
            [this](bool checked) { sendImageConfiguration(m_flipBtn, checked ? 1 : 0); });
    connect(m_disBtn, &QAbstractButton::clicked, this,
            [this](bool checked) { sendImageConfiguration(m_disBtn, checked ? 1 : 0); });
    connect(m_brightnessSlider, &QSlider::valueChanged, this,
            [this](int value) { sendImageConfiguration(m_brightnessSlider, value); });
    connect(m_contrastSlider, &QSlider::valueChanged, this,
            [this](int value) { sendImageConfiguration(m_contrastSlider, value); });
    connect(m_gammaSlider, &QSlider::valueChanged, this, [this](int value) { sendImageConfiguration(m_gammaSlider, value); });
    connect(m_DeEnSlider, &QSlider::valueChanged, this, [this](int value) { sendImageConfiguration(m_DeEnSlider, value); });
    connect(m_2DNRSlider, &QSlider::valueChanged, this, [this](int value) { sendImageConfiguration(m_2DNRSlider, value); });
    connect(m_3DNRSlider, &QSlider::valueChanged, this, [this](int value) { sendImageConfiguration(m_3DNRSlider, value); });
    connect(m_BtnRefresh, &QPushButton::clicked, this, [this]() { requestImageConfiguration(); });
    connect(m_BtnSave, &QPushButton::clicked, this, [this]() { saveCameraInfo(Tsm::SaveAction::Save); });
    connect(m_BtnReboot, &QPushButton::clicked, this, [this]() { saveCameraInfo(Tsm::SaveAction::Reboot); });
    connect(m_BtnInit, &QPushButton::clicked, this, [this]() { saveCameraInfo(Tsm::SaveAction::InitializeAndReboot); });

    // Capture, Recording
    connect(m_BtnSwCap, &QPushButton::clicked, this, &MainWindow::captureSoftware);
    connect(m_BtnStreamCap, &QPushButton::clicked, this, &MainWindow::captureStream);
}

void MainWindow::sendImageConfiguration(QWidget* control, int input) {
    if (m_applyImgCfg) return;
    if (!m_cmdService || !m_cmdService->isConnected()) {
        qWarning() << "Camera is not connected.";
        return;
    }
    if (!control) return;

    Tsm::ImageConfiguration settings;
    QString description;
    int value = input;

    if (control == m_calMode || control == m_colorMode) {
        auto* combo = qobject_cast<QComboBox*>(control);
        if (!combo || input < 0 || input >= combo->count()) return;
        bool ok = false;
        value = combo->itemData(input).toInt(&ok);
        if (!ok) return;

        if (control == m_calMode) {
            if (value < 1 || value > 3) return;
            settings.calibrationMode = static_cast<quint8>(value);
            if (value == 3) settings.intervalSeconds = 60;
            description = "Calibration mode";
        } else {
            if (value < 1 || value > 7) return;
            settings.palette = static_cast<quint8>(value);
            description = "Color mode";
        }
    } else if (control == m_mirrorBtn || control == m_flipBtn) {
        if (input != 0 && input != 1) return;
        const bool mirror = control == m_mirrorBtn ? input != 0 : m_mirrorBtn && m_mirrorBtn->isChecked();
        const bool flip = control == m_flipBtn ? input != 0 : m_flipBtn && m_flipBtn->isChecked();
        // 1: 모두 OFF, 2: Mirror, 3: Flip, 4: 모두 ON
        settings.mirrorFlip = static_cast<quint8>(1 + (mirror ? 1 : 0) + (flip ? 2 : 0));
        description = "Mirror/Flip";
    } else if (control == m_disBtn) {
        if (input != 0 && input != 1) return;
        // UI: 0 OFF / 1 ON → 프로토콜: 1 OFF / 2 ON
        settings.digitalStabilizer = static_cast<quint8>(input ? 2 : 1);
        description = input ? "DIS ON" : "DIS OFF";

    } else if (control == m_brightnessSlider || control == m_contrastSlider || control == m_gammaSlider ||
               control == m_DeEnSlider || control == m_2DNRSlider || control == m_3DNRSlider) {
        struct sliderInfo {
            const QWidget* control;
            int Tsm::ImageConfiguration::* member;
            const char* description;
        };

        const sliderInfo items[] = {
            {m_brightnessSlider, &Tsm::ImageConfiguration::brightness, "Brightness"},
            {m_contrastSlider, &Tsm::ImageConfiguration::contrast, "Contrast"},
            {m_gammaSlider, &Tsm::ImageConfiguration::gamma, "Gamma"},
            {m_DeEnSlider, &Tsm::ImageConfiguration::detail, "Detail"},
            {m_2DNRSlider, &Tsm::ImageConfiguration::noise2d, "2D NR"},
            {m_3DNRSlider, &Tsm::ImageConfiguration::noise3d, "3D NR"},
        };
        for (const auto& slider : items) {
            if (control != slider.control) continue;
            if (input < 0 || input > 10) return;

            settings.*slider.member = input;
            description = slider.description;
            break;
        }
    } else {
        qWarning() << "Unsupported image setting control.";
        return;
    }

    const QByteArray packet = Tsm::imageConfiguration(settings);
    if (packet.isEmpty()) {
        qWarning() << "Invalid image settings.";
        return;
    }
    if (m_cmdService->sendPacket(packet)) {
        qInfo().noquote() << description << "TX queued:" << value;
    } else {
        qWarning().noquote() << description << "send failed.";
    }
}
