#include "mainwindow.h"
#include "commandService.h"
#include "tsmProtocol.h"

#include <QDebug>
#include <QComboBox>
#include <QPushButton>
#include <QAbstractButton>

void MainWindow::camFunctionControl() {
    connect(m_calMode, &QComboBox::activated, this, [this](int index) { sendImageConfiguration(m_calMode, index); });
    connect(m_colorMode, &QComboBox::activated, this, [this](int index) { sendImageConfiguration(m_colorMode, index); });
    connect(m_mirrorBtn, &QAbstractButton::clicked, this,
            [this](bool checked) { sendImageConfiguration(m_mirrorBtn, checked ? 1 : 0); });
    connect(m_flipBtn, &QAbstractButton::clicked, this,
            [this](bool checked) { sendImageConfiguration(m_flipBtn, checked ? 1 : 0); });
    connect(m_disBtn, &QAbstractButton::clicked, this,
            [this](bool checked) { sendImageConfiguration(m_disBtn, checked ? 1 : 0); });
}

void MainWindow::sendImageConfiguration(QWidget* control, int input) {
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