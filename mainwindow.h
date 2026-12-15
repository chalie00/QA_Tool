#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonObject>

#include "appPath.h"
#include "config.h"
#include "tsmProtocol.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class CommandService;
class StreamService;
class VideoWidget;
class QPushButton;
class QEvent;
class QLabel;
class QLineEdit;
class QFrame;
class QComboBox;
class QAbstractButton;
class QSlider;
class QResizeEvent;

namespace Tsm {
struct Frame;
}

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    Ui::MainWindow* ui;
    void updateCameraPanelVisibility();
    // UI 생성이 완료된 뒤에만 크기를 검사
    bool m_responsiveUiReady = false;

    AppPaths m_paths;
    QMap<QString, ModelConfig> m_models;

    StreamService* m_streamService = nullptr;
    VideoWidget* m_videoWidget = nullptr;
    CommandService* m_cmdService = nullptr;

    QPushButton* m_activeLensButton = nullptr;

    QWidget* m_ptzPanel = nullptr;
    QPushButton* m_BtnZoomIn = nullptr;
    QPushButton* m_BtnZoomOut = nullptr;
    QPushButton* m_BtnFocusFar = nullptr;
    QPushButton* m_BtnFocusNear = nullptr;
    QPushButton* m_BtnAutoFocus = nullptr;
    QPushButton* m_BtnDZoomIn = nullptr;
    QPushButton* m_BtnDZoomOut = nullptr;

    QPushButton* m_BtnSave = nullptr;
    QPushButton* m_BtnRefresh = nullptr;
    QPushButton* m_BtnReboot = nullptr;
    QPushButton* m_BtnInit = nullptr;
    QPushButton* m_BtnSwCap = nullptr;
    QPushButton* m_BtnStreamCap = nullptr;
    QPushButton* m_BtnRecording = nullptr;

    QLineEdit* m_zoomPosEdit = nullptr;
    QLineEdit* m_zoomSpdEdit = nullptr;
    QLineEdit* m_focusPosEdit = nullptr;
    QLineEdit* m_focusSpdEdit = nullptr;
    QLineEdit* m_dzoomEdit = nullptr;

    QComboBox* m_calMode = nullptr;
    QComboBox* m_colorMode = nullptr;

    QAbstractButton* m_mirrorBtn = nullptr;
    QAbstractButton* m_flipBtn = nullptr;
    QAbstractButton* m_disBtn = nullptr;

    QSlider* m_brightnessSlider = nullptr;
    QLabel* m_brightnessValue = nullptr;
    QSlider* m_contrastSlider = nullptr;
    QSlider* m_gammaSlider = nullptr;
    QSlider* m_DeEnSlider = nullptr;
    QSlider* m_2DNRSlider = nullptr;
    QSlider* m_3DNRSlider = nullptr;

    // UI 초기값 Init 시 Event 방지
    bool m_applyImgCfg = false;
    // 재연결
    bool m_reConnect = false;
    bool m_waitBoot = false;
    bool m_lensPosReceived = false;

    // Zoom Value
    quint16 m_currentZoomPos = 0;
    int m_zoomMax = 0;
    int m_zoomMin = 0;
    int m_zoomSpd = 2;

    // Focus Value
    quint16 m_currentFocusPos = 0;
    int m_focusMax = 0;
    int m_focusMin = 0;
    int m_focusSpd = 2;

    // D-Zoom Value
    int m_digitalZoom = 10;

    // Recording
    bool m_recordingRequested = false;
    bool m_recordingStopping = false;

    QFrame* ptzUI_Init();

    void mainLayout_Init();
    void camConnect_Init();
    QWidget* lensDetailCtrl_Init(QWidget* parent);
    void allUI_Init();
    void camCtrlLayout_Init();
    QWidget* camFunc_Init(QWidget* parent);

    void saveSelectedModel();

    void setupConnections();
    void stopLens();
    void connectSelectedModel();
    void showSelectedModel();
    bool loadInitConfig();
    void captureSoftware();
    void captureStream();
    void toggleRecording();
    void initStreaming();
    void updateMinMaxWinSize();

    void resetCamInfo();
    void requestCameraInfo();
    void updateLensPosition(const Tsm::Frame& frame);
    void updateLensLimit(const Tsm::Frame& frame);
    void updateCameraInfo(const Tsm::Frame& frame);
    void requestImageConfiguration();
    void updateImageConfiguration(const Tsm::Frame& frame);
    void saveCameraInfo(Tsm::SaveAction action);

    void lensFunctionControl();
    void camFunctionControl();
    void sendImageConfiguration(QWidget* control, int index);
};
#endif  // MAINWINDOW_H
