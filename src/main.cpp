#include <QApplication>
#include "MainWindow.h"
#include "Theme.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("Process Management Simulator");
    app.setStyle("Fusion");                 // consistent look on every desktop
    app.setStyleSheet(Theme::styleSheet()); // dark theme

    MainWindow window;
    window.show();
    return app.exec();
}
