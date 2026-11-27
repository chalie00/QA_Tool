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
class QVideoWidget;
class QPushButton;
class QEvent;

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
    QVideoWidget *m_videoWidget = nullptr;
    CommandService* m_cmdService = nullptr;
    QPushButton* m_activeLensButton = nullptr;

    void ui_init();

    bool loadInitConfig();
    void saveSelectedModel();
    void showSelectedModel();
    void connectSelectedModel();
    void setupConnections();
    void stopLens();
};
#endif // MAINWINDOW_H
