#include "ui/TestWindow.h"
#include "app/CaptureSession.h"
#include <QApplication>
#include <QPushButton>
#include <QTimer>
#include <QWindow>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    TestWindow window;
    CaptureSession session(window);
    window.show();

    if (app.arguments().contains("--smoke-test")) {
        QTimer::singleShot(750, &window, [&] {
            if (!window.windowHandle() || !window.windowHandle()->isExposed()
                || !window.exitButton.isVisible() || window.grab().isNull()) {
                app.exit(1);
                return;
            }
            window.exitButton.click();
        });
    }
    return app.exec();
}
