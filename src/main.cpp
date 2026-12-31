#include "app/TrayController.h"
#include "platform/WindowDetector.h"
#include <QApplication>
#include <QMessageBox>
#include <QTimer>

int main(int argc, char *argv[])
{
    if(argc==4 && QByteArrayView(argv[1])=="--query-regions")
        return WindowDetector::runQuery(argv[2],argv[3]);
    QApplication app(argc, argv);
    app.setApplicationName("Cloudscreen");
    app.setApplicationVersion(C_SCREEN_BASE_VERSION);
    const bool smoke = app.arguments().contains("--smoke-test");
    const bool atLogin = !smoke && app.arguments().contains("--autostart");
    InstanceGuard guard(smoke ? "CloudsNa.C_Screen.Smoke" : "CloudsNa.C_Screen");
    if (!guard.valid()) {
        QMessageBox::critical(nullptr, "Cloudscreen", "无法检查程序运行状态，请重试。");
        return 1;
    }
    if (guard.duplicate()) return smoke ? 1 : 0;

    std::unique_ptr<Settings> preferences;
    if (!smoke) preferences=std::make_unique<Settings>(Settings::defaultPath());
    CaptureSession session;
    TrayController controller(session,preferences.get());
    QObject::connect(&guard, &InstanceGuard::launchedAgain, &controller, &TrayController::remind);
    // Explorer may still be starting at login. Avoid flashing the fallback window.
    if(atLogin && !QSystemTrayIcon::isSystemTrayAvailable()){
        QTimer *poll=new QTimer(&app);
        QObject::connect(poll,&QTimer::timeout,&controller,[poll,&controller,tries=0]() mutable {
            const bool ready=QSystemTrayIcon::isSystemTrayAvailable();
            if(!ready && ++tries<40)return;
            poll->stop();
            controller.start(ready);
        });
        poll->start(500);
    }else controller.start(QSystemTrayIcon::isSystemTrayAvailable());
    if (smoke) {
        QTimer::singleShot(600, &app, [&] { app.exit(controller.ready() ? 0 : 1); });
    }
    return app.exec();
}
