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

    QWidget* ptzPanel = nullptr;
    QWidget* m_lensDetailsPanel = nullptr;
    QPushButton* m_activeLensButton = nullptr;
    QPushButton* m_buttonZoomIn = nullptr;
    QPushButton* m_buttonZoomOut = nullptr;
    QPushButton* m_buttonFocusFar = nullptr;
    QPushButton* m_buttonFocusNear = nullptr;
    QPushButton* m_buttonAutoFocus = nullptr;
    QLineEdit* m_zoomPosEdit = nullptr;
    QLineEdit* m_zoomSpdEdit = nullptr;
    QLineEdit* m_focusPosEdit = nullptr;
    QLineEdit* m_focusSpdEdit = nullptr;

    QFrame* ptzUI_Init();

    void mainLayout_Init();
    void camConnect_Init();
    void lensDetailCtrl_Init();
    void allUI_Init();
    void createCamCtrl_Init();

    bool loadInitConfig();
    void saveSelectedModel();
    void showSelectedModel();
    void connectSelectedModel();
    void setupConnections();
    void stopLens();
    void resetCamInfo();
    void requestCameraInfo();
    void updateCameraInfo(const Tsm::Frame& frame);


};
#endif // MAINWINDOW_H
