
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

void MainWindow::resetCamInfo() {
    ui->buttonRefreshCameraInfo->setEnabled(false);
    ui->cameraInfoStateLabel->setText(tr("Not connected"));
    for (int i = 0; i < ui->cameraInfoTree->topLevelItemCount(); ++i) {
        ui->cameraInfoTree->topLevelItem(i)->setText(1, QStringLiteral("-"));
        ui->cameraInfoTree->topLevelItem(i)->setToolTip(1, QString());
    }
}

void MainWindow::requestCameraInfo() {
    if (!m_cmdService || !m_cmdService->isConnected())
        return;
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
        case 1: detector = QStringLiteral("WN2 640"); break;
        case 2: detector = QStringLiteral("SE5 1280"); break;
        default: break;
        }
        QString lens = tr("Unknown");
        switch (frame.data[1]) {
        case 0: lens = QStringLiteral("FIXED"); break;
        case 1: lens = QStringLiteral("H5147E"); break;
        case 2: lens = QStringLiteral("H5187A"); break;
        case 3: lens = QStringLiteral("H5149A"); break;
        default: break;
        }
        value = tr("Detector: %1\nLens: %2")
            .arg(idText(frame.data[0], detector)).arg(idText(frame.data[1], lens));
        break;
    }
    case Tsm::Command::Version1:
        row = 4;
        value = tr("Boot: %1 / %2\nApp: %3 / %4")
            .arg(version(frame.half(0, 1))).arg(date(frame.data[1]))
            .arg(version(frame.half(2, 1))).arg(date(frame.data[3]));
        break;
    case Tsm::Command::Version2:
        row = 5;
        value = tr("ISP: %1 / %2")
            .arg(version(frame.half(0, 1))).arg(date(frame.data[1]));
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