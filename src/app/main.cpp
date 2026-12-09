#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName("Photo-Duel");
    QApplication::setOrganizationName("Photo-Duel");

    MainWindow window;
    window.show();
    return QApplication::exec();
}
