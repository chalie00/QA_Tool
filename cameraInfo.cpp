
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "tsmProtocol.h"
#include "commandService.h"

#include <QPushButton>
#include <QLabel>
#include <QTreeWidget>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QAbstractButton>
#include <QComboBox>
#include <QSlider>
#include <QScopedValueRollback>
#include <QLineEdit>

void MainWindow::resetCamInfo() {
    ui->buttonRefreshCameraInfo->setEnabled(false);
    ui->cameraInfoStateLabel->setText(tr("Not connected"));
    for (int i = 0; i < ui->cameraInfoTree->topLevelItemCount(); ++i) {
        ui->cameraInfoTree->topLevelItem(i)->setText(1, QStringLiteral("-"));
        ui->cameraInfoTree->topLevelItem(i)->setToolTip(1, QString());
    }
}

void MainWindow::requestCameraInfo() {
    if (!m_cmdService || !m_cmdService->isConnected()) return;
    if (m_cmdService->sendPacket(Tsm::request(Tsm::GeneralQuery::All))) {
        ui->cameraInfoStateLabel->setText(tr("Requested (0x7100)"));
    } else {
        ui->cameraInfoStateLabel->setText(tr("Request failed"));
    }
}

void MainWindow::updateCameraInfo(const Tsm::Frame& frame) {
    // ICD DATA indexes are one-based; Frame accessors are zero-based.
    const auto state = [](quint8 value, const QString& zero, const QString& one) {
        if (value == 0) return zero;
        if (value == 1) return one;
        return QStringLiteral("Unknown (%1)").arg(value);
    };
    const auto version = [](quint16 value) {
        const QString hex = QString::number(value, 16).rightJustified(4, QLatin1Char('0'));
        // ICD example: 0x100a -> 1.00.a (hex digit fields, not a decimal integer).
        return hex.left(1) + QLatin1Char('.') + hex.mid(1, 2) + QLatin1Char('.') + hex.right(1);
    };
    const auto date = [](quint32 value) {
        const QString hex = QString::number(value, 16).rightJustified(8, QLatin1Char('0'));
        return hex.left(4) + QLatin1Char('-') + hex.mid(4, 2) + QLatin1Char('-') + hex.right(2);
    };
    const auto idText = [](quint32 value, const QString& name) {
        return QStringLiteral("%1 (0x%2)").arg(name).arg(value, 8, 16, QLatin1Char('0'));
    };

    int row = -1;
    QString value;
    switch (static_cast<Tsm::Command>(frame.command)) {
        case Tsm::Command::Alarm:
            row = 0;
            value = tr("Detector: %1 / Lens: %2\nISP: %3 / AF: %4\nFan: %5")
                        .arg(state(frame.byte(0, 0), tr("Normal"), tr("Fault")))
                        .arg(state(frame.byte(0, 1), tr("Normal"), tr("Fault")))
                        .arg(state(frame.byte(0, 2), tr("Normal"), tr("Fault")))
                        .arg(state(frame.byte(0, 3), tr("Available"), tr("Unavailable")))
                        .arg(state(frame.byte(1, 0), tr("Normal"), tr("Fault")));
            break;
        case Tsm::Command::Status:
            row = 1;
            value = tr("Boot: %1 / NUC: %2\nAF: %3 / Lens: %4\nSave: %5 / Initialize: %6")
                        .arg(state(frame.byte(0, 0), tr("Booting"), tr("Ready")))
                        .arg(state(frame.byte(0, 1), tr("Idle"), tr("Running")))
                        .arg(state(frame.byte(0, 2), tr("Idle"), tr("Running")))
                        .arg(state(frame.byte(0, 3), tr("Stopped"), tr("Moving")))
                        .arg(state(frame.byte(1, 0), tr("Idle"), tr("Running")))
                        .arg(state(frame.byte(1, 1), tr("Idle"), tr("Running")));
            break;
        case Tsm::Command::Temperature:
            row = 2;
            value = tr("System: %1 °C / Detector: %2 °C\nLens: %3 °C")
                        .arg(frame.signedHalf(0, 0) / 100.0, 0, 'f', 2)
                        .arg(frame.signedHalf(0, 1) / 100.0, 0, 'f', 2)
                        .arg(frame.signedHalf(1, 0) / 100.0, 0, 'f', 2);
            break;
        case Tsm::Command::Identification: {
            row = 3;
            QString detector = tr("Unknown");
            switch (frame.data[0]) {
                case 1:
                    detector = QStringLiteral("WN2 640");
                    break;
                case 2:
                    detector = QStringLiteral("SE5 1280");
                    break;
                default:
                    break;
            }
            QString lens = tr("Unknown");
            switch (frame.data[1]) {
                case 0:
                    lens = QStringLiteral("FIXED");
                    break;
                case 1:
                    lens = QStringLiteral("H5147E");
                    break;
                case 2:
                    lens = QStringLiteral("H5187A");
                    break;
                case 3:
                    lens = QStringLiteral("H5149A");
                    break;
                default:
                    break;
            }
            value = tr("Detector: %1\nLens: %2").arg(idText(frame.data[0], detector)).arg(idText(frame.data[1], lens));
            break;
        }
        case Tsm::Command::Version1:
            row = 4;
            value = tr("Boot: %1 / %2\nApp: %3 / %4")
                        .arg(version(frame.half(0, 1)))
                        .arg(date(frame.data[1]))
                        .arg(version(frame.half(2, 1)))
                        .arg(date(frame.data[3]));
            break;
        case Tsm::Command::Version2:
            row = 5;
            value = tr("ISP: %1 / %2").arg(version(frame.half(0, 1))).arg(date(frame.data[1]));
            break;
        default:
            return;
    }

    auto* item = ui->cameraInfoTree->topLevelItem(row);
    item->setText(1, value);
    QStringList raw;
    for (quint32 word : frame.data)
        raw.append(QStringLiteral("%1").arg(word, 8, 16, QLatin1Char('0')));
    item->setToolTip(1, value + QStringLiteral("\nDATA: ") + raw.join(QLatin1Char(' ')));
    ui->cameraInfoStateLabel->setText(tr("Updated %1").arg(QTime::currentTime().toString("HH:mm:ss")));
}

void MainWindow::updateLensPosition(const Tsm::Frame& frame) {
    if (frame.command != static_cast<quint16>(Tsm::Command::LensPosition)) return;

    const quint8 zoomSpd = frame.byte(0, 0);
    const quint8 focusSpd = frame.byte(0, 1);
    const quint16 zoomPos = frame.half(2, 0);
    const quint16 focusPos = frame.half(2, 1);
    m_currentZoomPos = zoomPos;
    m_currentFocusPos = focusPos;
    m_lensPosReceived = true;

    if (zoomSpd <= 4) m_zoomSpd = zoomSpd;
    if (focusSpd <= 4) m_focusSpd = focusSpd;

    const auto updateEdit = [](QLineEdit* edit, int value) {
        // 사용자가 실제로 수정 중인 값만 보호
        if (edit->hasFocus() && edit->isModified()) return;
        edit->setText(QString::number(value));
    };

    updateEdit(m_zoomPosEdit, zoomPos);
    updateEdit(m_focusPosEdit, focusPos);
    updateEdit(m_zoomSpdEdit, zoomSpd);
    updateEdit(m_focusSpdEdit, focusSpd);
}

void MainWindow::updateLensLimit(const Tsm::Frame& frame) {
    if (frame.command != static_cast<quint16>(Tsm::Command::LensLimit)) return;
    qInfo() << "LensLimit received:" << QString::number(frame.data[0], 16) << QString::number(frame.data[1], 16)
            << QString::number(frame.data[2], 16) << QString::number(frame.data[3], 16);

    const quint16 zoomMin = frame.half(2, 0);
    const quint16 zoomMax = frame.half(2, 1);
    const quint16 focusMin = frame.half(3, 0);
    const quint16 focusMax = frame.half(3, 1);
    if (zoomMin > zoomMax || focusMin > focusMax) return;
    m_zoomMin = zoomMin;
    m_zoomMax = zoomMax;
    m_focusMin = focusMin;
    m_focusMax = focusMax;
}

void MainWindow::requestImageConfiguration() {
    if (!m_cmdService || !m_cmdService->isConnected()) return;
    m_cmdService->sendPacket(Tsm::request(Tsm::ImageQuery::Configuration1));
}

void MainWindow::updateImageConfiguration(const Tsm::Frame& frame) {
    if (frame.command != static_cast<quint16>(Tsm::Command::ImageSettings1)) return;
    QScopedValueRollback<bool> guard(m_applyImgCfg, true);

    // Calibration Mode
    const int caliMode = frame.byte(0, 0);
    if (caliMode <= 2) {
        const int index = m_calMode->findData((caliMode + 1));
        if (index >= 0) m_calMode->setCurrentIndex(index);
    }
    // Mirror Flip
    const int mirrorFlip = frame.byte(1, 0);
    if (mirrorFlip <= 3) {
        m_mirrorBtn->setChecked((mirrorFlip & 0x01) != 0);
        m_flipBtn->setChecked((mirrorFlip & 0x02) != 0);
    }

    // Color Mode
    const int colorMode = frame.byte(1, 1);
    if (colorMode <= 6) {
        const int index = m_colorMode->findData((colorMode + 1));
        if (index >= 0) m_colorMode->setCurrentIndex(index);
    }
    auto updateSlider = [](QSlider* slider, quint8 value) {
        if (value >= 0 && value <= 10) slider->setValue(value);
    };
    updateSlider(m_brightnessSlider, frame.byte(1, 2));
    updateSlider(m_contrastSlider, frame.byte(1, 3));
    updateSlider(m_gammaSlider, frame.byte(2, 0));
    updateSlider(m_DeEnSlider, frame.byte(2, 1));
    updateSlider(m_2DNRSlider, frame.byte(2, 2));
    updateSlider(m_3DNRSlider, frame.byte(2, 3));

    // D-Zoom
    const int digitalZoom = frame.byte(3, 0);
    if (digitalZoom >= 10 && digitalZoom <= 80) {
        m_digitalZoom = digitalZoom;
        m_dzoomEdit->setText(QString("X%1").arg(m_digitalZoom / 10.0));
    }

    // DIS
    const int dis = frame.byte(3, 1);
    if (dis <= 1) {
        m_disBtn->setChecked(dis == 1);
    }
}

void MainWindow::saveCameraInfo(Tsm::SaveAction action) {
    if (!m_cmdService || !m_cmdService->isConnected()) return;

    const bool reboot = action == Tsm::SaveAction::Reboot || action == Tsm::SaveAction::InitializeAndReboot;
    if (reboot) {
        m_reConnect = true;
        m_waitBoot = true;
    }
    if (!m_cmdService->sendPacket(Tsm::saveParameters(action))) {
        if (reboot) {
            m_reConnect = false;
            m_waitBoot = false;
        }
        return;
    }
}