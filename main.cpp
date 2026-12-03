#include "mainwindow.h"

#include <QApplication>
#include <QStyleHints>
#include <QIcon>

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName("TBT");
    QCoreApplication::setApplicationName("TestTool");

    QApplication a(argc, argv);
    a.setWindowIcon(QIcon(":/icons/TBT_LOGO.ico"));

    MainWindow w;
    w.setWindowTitle("TestTool");
    w.showMaximized();
    return QApplication::exec();
}
