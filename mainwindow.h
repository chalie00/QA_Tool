#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonObject>

#include "appPath.h"
#include "config.h"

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

namespace Tsm { struct Frame; }


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    bool event(QEvent* event) override;

private:
    Ui::MainWindow *ui;

    AppPaths m_paths;
    QMap<QString, ModelConfig> m_models;

    StreamService *m_streamService = nullptr;
    VideoWidget *m_videoWidget = nullptr;
    CommandService* m_cmdService = nullptr;

    QPushButton* m_activeLensButton = nullptr;

    QWidget* ptzPanel = nullptr;
    QPushButton* m_buttonZoomIn = nullptr;
    QPushButton* m_buttonZoomOut = nullptr;
    QPushButton* m_buttonFocusFar = nullptr;
    QPushButton* m_buttonFocusNear = nullptr;
    QPushButton* m_buttonAutoFocus = nullptr;

    QLineEdit* m_zoomPosEdit = nullptr;
    QLineEdit* m_zoomSpdEdit = nullptr;
    QLineEdit* m_focusPosEdit = nullptr;
    QLineEdit* m_focusSpdEdit = nullptr;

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

    QFrame* ptzUI_Init();

    void mainLayout_Init();
    void camConnect_Init();
    QWidget* lensDetailCtrl_Init(QWidget* parent);
    void allUI_Init();
    void camCtrlLayout_Init();
    QWidget* camFunc_Init(QWidget* parent);

    bool loadInitConfig();
    void saveSelectedModel();
    void showSelectedModel();
    void connectSelectedModel();
    void setupConnections();
    void stopLens();
    void resetCamInfo();
    void requestCameraInfo();
    void updateCameraInfo(const Tsm::Frame& frame);

    void camFunctionControl();
    void sendImageConfiguration(QWidget* control, int index);


};
#endif // MAINWINDOW_H
