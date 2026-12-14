#include "MainWindow.h"
#include "Version.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName("Photo Duel");
    QApplication::setApplicationVersion(PHOTO_DUEL_VERSION);
    QApplication::setOrganizationName("Photo Duel");
    QApplication::setDesktopFileName(PHOTO_DUEL_APPLICATION_ID);

    QIcon applicationIcon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256})
        applicationIcon.addFile(QString(":/icons/PhotoDuel-%1.png").arg(size));
    QApplication::setWindowIcon(applicationIcon);

    MainWindow window;
    window.show();
    const QStringList arguments = QApplication::arguments();
    if (arguments.size() > 1)
        window.openFolder(arguments.at(1));
    return QApplication::exec();
}
