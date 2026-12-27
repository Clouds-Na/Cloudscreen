#include "TrayController.h"
#include <QApplication>
#include <QPainter>

static QIcon trayIcon()
{
    QIcon icon;
    for (int size : {16, 20, 24, 32, 48, 64}) {
        QPixmap image(size, size);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(size / 32., size / 32.);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#1454c2"));
        p.drawRoundedRect(QRectF(0,0,32,32), 8, 8);
        p.setPen(QPen(Qt::white, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        for (int i=0; i<4; ++i) {
            p.drawLine(7, 12, 7, 7);
            p.drawLine(7, 7, 12, 7);
            p.translate(32,0);
            p.rotate(90);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#65f5d3"));
        p.drawEllipse(QPointF(16,16), 3.5, 3.5);
        p.end();
        icon.addPixmap(image);
    }
    return icon;
}

TrayController::TrayController(CaptureSession &s) : session(s)
{
    tray.setParent(this);
    tray.setIcon(trayIcon());
    tray.setContextMenu(&menu);
    captureAction = menu.addAction("截图");
    auto *quick = menu.addAction("快速截图 · 松手复制");
    quick->setObjectName("quick");
    connect(quick,&QAction::triggered,this,[this]{request(true,true);});
    auto *pin=menu.addAction("从剪贴板贴图");
    pin->setObjectName("pinClipboard");
    connect(pin,&QAction::triggered,this,[this]{
        if (!stopped && !session.busy() && !session.pinClipboard())
            notify("未读到图片，请先复制图片再试。",true);
    });
    retryAction = menu.addAction("重新注册 Ctrl+Alt+J");
    menu.addSeparator();
    auto *quit = menu.addAction("退出 C_Screen");
    captureAction->setObjectName("capture");
    retryAction->setObjectName("retry");
    quit->setObjectName("quit");
    connect(quit, &QAction::triggered, qApp, &QApplication::quit);
    connect(captureAction, &QAction::triggered, this, [this]{ request(true); });
    connect(retryAction, &QAction::triggered, this, [this]{ updateHotkey(); });
    connect(&tray, &QSystemTrayIcon::activated, this, [this](auto reason) {
        if (reason == QSystemTrayIcon::Trigger) request(true);
    });
    connect(&hotkey, &GlobalHotkey::requested, this, [this]{ request(false); });
    connect(&session, &CaptureSession::completed, this, [this](const QString &text, bool error) {
        if (stopped) return;
        if (fallback) {
            fallback->status.setStyleSheet(error ? "color:#b13527;" : "");
            fallback->status.setText(text);
            fallback->show();
            fallback->raise();
            fallback->activateWindow();
        } else if (error) notify(text, true);
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, &TrayController::shutdown);
}

TrayController::~TrayController() { shutdown(); }

void TrayController::start(bool trayAvailable)
{
    usingTray = trayAvailable;
    qApp->setQuitOnLastWindowClosed(!usingTray);
    if (!usingTray) {
        fallback = std::make_unique<TestWindow>();
        fallback->setWindowIcon(tray.icon());
        connect(&fallback->startButton, &QPushButton::clicked, this, [this]{ request(false); });
        fallback->status.setText("系统托盘不可用，请使用窗口截图。");
        fallback->show();
        return;
    }
    tray.show();
    updateHotkey();
}

void TrayController::updateHotkey()
{
    const bool ok = hotkey.bind();
    captureAction->setText(ok ? "截图并编辑\tCtrl+Alt+J" : "截图并编辑");
    retryAction->setVisible(!ok);
    tray.setToolTip("C_Screen · " + hotkey.description() + "\n左键截图 · 右键菜单");
    if (!ok) notify(hotkey.description() + "。可左键点击图标截图，或右键重新注册。", true);
}

void TrayController::request(bool fromTray, bool quick)
{
    if (stopped || session.busy()) return;
    const bool closeMenu = fromTray || menu.isVisible();
    if (menu.isVisible()) menu.hide();
    if (fallback) Desktop::hideLauncher(*fallback);
    session.start(fallback ? 160 : (closeMenu ? CaptureSession::MenuDelayMs : 0),quick);
}

void TrayController::notify(const QString &text, bool warning)
{
    tray.showMessage("C_Screen", text, warning ? QSystemTrayIcon::Warning
                                            : QSystemTrayIcon::Information, 3000);
}

void TrayController::remind()
{
    if (stopped || session.busy()) return;
    if (usingTray) notify("已在后台运行。左键截图，右键退出。\n" + hotkey.description(), false);
    else {
        fallback->showNormal();
        fallback->raise();
        fallback->activateWindow();
    }
}

bool TrayController::ready() const
{
    return usingTray ? tray.isVisible() && !tray.icon().isNull() : fallback && fallback->isVisible();
}

void TrayController::shutdown()
{
    if (stopped) return;
    stopped = true;
    hotkey.release();
    session.stop();
    menu.hide();
    tray.hide();
    if (fallback) fallback->hide();
}
