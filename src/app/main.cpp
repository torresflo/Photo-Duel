#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName("Photo-Duel");
    QApplication::setOrganizationName("Photo-Duel");

    MainWindow window;
    window.show();
    const QStringList arguments = QApplication::arguments();
    if (arguments.size() > 1)
        window.openFolder(arguments.at(1));
    return QApplication::exec();
}
