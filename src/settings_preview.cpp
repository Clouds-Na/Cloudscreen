#include "ui/SettingsWindow.h"
#include <QApplication>

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setApplicationName("Cloudscreen Settings Preview");
    SettingsWindow window;
    window.openPage(0);
    return app.exec();
}
