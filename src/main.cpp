#include "app/TrayController.h"
#include <QApplication>
#include <QMessageBox>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("C_Screen");
    app.setApplicationVersion("0.6.0");
    const bool smoke = app.arguments().contains("--smoke-test");
    InstanceGuard guard(smoke ? "CloudsNa.C_Screen.Smoke" : "CloudsNa.C_Screen");
    if (!guard.valid()) {
        QMessageBox::critical(nullptr, "C_Screen", "无法检查程序运行状态，请重试。");
        return 1;
    }
    if (guard.duplicate()) return smoke ? 1 : 0;

    CaptureSession session;
    TrayController controller(session);
    QObject::connect(&guard, &InstanceGuard::launchedAgain, &controller, &TrayController::remind);
    controller.start(QSystemTrayIcon::isSystemTrayAvailable());
    if (smoke) {
        QTimer::singleShot(600, &app, [&] { app.exit(controller.ready() ? 0 : 1); });
    }
    return app.exec();
}
