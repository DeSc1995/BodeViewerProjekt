#include "mainwindow.h"
#include <QApplication>
#include <QIcon>  // Wichtig für das Icon

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // Icon aus der Resource-Datei setzen
    a.setWindowIcon(QIcon(":/icon/icon/bode_icon.ico"));

    MainWindow w;
    w.show();

    return a.exec();
}

