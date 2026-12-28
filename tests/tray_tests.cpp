#include "app/TrayController.h"
#include "ui/Overlay.h"
#include <QApplication>
#include <QProcess>
#include <QScreen>
#include <QtTest/QTest>
#include <windows.h>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr,"Line %d failed: %s\n",__LINE__,#expr);return 1;} } while(false)

static Overlay *visibleOverlay()
{
    for (auto *widget : QApplication::topLevelWidgets())
        if (widget->isVisible() && dynamic_cast<Overlay*>(widget))
            return static_cast<Overlay*>(widget);
    return nullptr;
}

static QImage pattern(QScreen *s)
{
    QImage image(s->size(), QImage::Format_RGB32);
    image.fill(QColor("#183347"));
    return image;
}

static int sessionChecks()
{
    int calls=0;
    CaptureSession session([&](QScreen *s){ ++calls; return pattern(s); },
                           [](const QImage &){return false;});
    session.start(100);
    session.stop();
    QTest::qWait(180);
    CHECK(!session.busy() && !calls && !visibleOverlay());
    for(int i=0;i<6;++i) session.start(0);
    CHECK(QTest::qWaitFor([]{return visibleOverlay()!=nullptr;},1000));
    CHECK(calls==1 && session.busy());
    session.stop();
    CHECK(!visibleOverlay() && !session.busy());
    return 0;
}

// Optional interactive desktop check. Only send the registered combination when
// our own fixture has focus and no physical modifier is already held.
static int foregroundFixture()
{
    QWidget fixture;
    fixture.setWindowTitle("C_Screen · 快捷键测试");
    fixture.resize(350,160);
    fixture.show();
    fixture.activateWindow();
    const auto hwnd = reinterpret_cast<HWND>(fixture.winId());
    SetForegroundWindow(hwnd);
    CHECK(QTest::qWaitFor([&]{return GetForegroundWindow()==hwnd;},2200));
    for (int key : {VK_CONTROL,VK_MENU,VK_SHIFT,VK_LWIN,VK_RWIN,0x4a})
        CHECK(!(GetAsyncKeyState(key)&0x8000));
    INPUT keys[6]{};
    WORD sequence[] = {VK_CONTROL,VK_MENU,'A','A',VK_MENU,VK_CONTROL};
    for(int i=0;i<6;++i) {
        keys[i].type=INPUT_KEYBOARD;
        keys[i].ki.wVk=sequence[i];
        if (i>=3) keys[i].ki.dwFlags=KEYEVENTF_KEYUP;
    }
    CHECK(GetForegroundWindow()==hwnd);
    CHECK(SendInput(6,keys,sizeof(INPUT))==6);
    CHECK(QTest::qWaitFor([&]{return GetForegroundWindow()!=hwnd;},2000));
    CHECK(QTest::qWaitFor([&]{return GetForegroundWindow()==hwnd;},2000));
    return 0;
}

static int keyboardCheck()
{
    CaptureSession session(pattern,[](const QImage &){return false;});
    TrayController controller(session);
    controller.start(true);
    auto *tray=controller.findChild<QSystemTrayIcon*>();
    CHECK(tray && !tray->contextMenu()->findChild<QAction*>("retry")->isVisible());
    QProcess fixture;
    fixture.setProcessChannelMode(QProcess::ForwardedChannels);
    fixture.start(QCoreApplication::applicationFilePath(),{"--foreground-fixture"});
    CHECK(QTest::qWaitFor([]{return visibleOverlay()!=nullptr;},4000));
    QTest::qWait(250);
    CHECK(visibleOverlay()->isActiveWindow());
    QTest::keyClick(visibleOverlay(),Qt::Key_Escape);
    CHECK(QTest::qWaitFor([&]{return fixture.state()==QProcess::NotRunning;},3000));
    CHECK(fixture.exitCode()==0);
    puts("OS keyboard shortcut, cross-process activation and focus return passed");
    return 0;
}

// The native run explicitly opts into a temporary tray icon and shortcut.
// It uses a synthetic desktop and a memory sink, never the system clipboard.
static int desktopChecks(QApplication &app)
{
    CHECK(QSystemTrayIcon::isSystemTrayAvailable());
    const QString name = QString("C_Screen.Test.%1").arg(app.applicationPid());
    InstanceGuard first(name);
    CHECK(first.valid() && !first.duplicate());
    int reminders=0;
    QObject::connect(&first,&InstanceGuard::launchedAgain,[&]{++reminders;});
    CHECK(QProcess::execute(app.applicationFilePath(),{"--second",name})==0);
    CHECK(QTest::qWaitFor([&]{return reminders==1;},2000));
    puts("Second process notified original instance");

    // Occupy the shortcut under another ID. An unrelated owner's binding is never removed.
    constexpr int blocker=0x1274;
    const bool ownBlocker=RegisterHotKey(nullptr,blocker,MOD_ALT|MOD_CONTROL|MOD_NOREPEAT,'A');
    CHECK(ownBlocker || GetLastError()==ERROR_HOTKEY_ALREADY_REGISTERED);
    int grabs=0,writes=0;
    CaptureSession session([&](QScreen *s){++grabs;return pattern(s);},
                           [&](const QImage &image){++writes;return !image.isNull();});
    TrayController controller(session);
    controller.start(true);
    CHECK(controller.ready() && !app.quitOnLastWindowClosed());
    auto *tray=controller.findChild<QSystemTrayIcon*>();
    CHECK(tray && tray->contextMenu());
    auto *menu=tray->contextMenu();
    auto *capture=menu->findChild<QAction*>("capture");
    auto *retry=menu->findChild<QAction*>("retry");
    auto *quit=menu->findChild<QAction*>("quit");
    CHECK(capture && retry && quit && retry->isVisible());
    CHECK(tray->toolTip().contains("占用"));
    capture->trigger();
    CHECK(QTest::qWaitFor([]{return visibleOverlay()!=nullptr;},2000));
    QTest::keyClick(visibleOverlay(),Qt::Key_Escape);
    CHECK(!session.busy() && !writes);
    if (!ownBlocker) {
        retry->trigger();
        CHECK(retry->isVisible());
        controller.shutdown();
        CHECK(!tray->isVisible());
        fprintf(stderr,"External shortcut in use. Conflict and tray fallback passed; rebind skipped.\n");
        return 0;
    }
    CHECK(UnregisterHotKey(nullptr,blocker));
    retry->trigger();
    CHECK(!retry->isVisible());
    CHECK(!RegisterHotKey(nullptr,blocker,MOD_CONTROL|MOD_ALT,'A'));
    puts("Conflict fallback, tray menu, cancellation, retry passed");

    for(int i=0;i<5;++i)
        CHECK(PostThreadMessageW(GetCurrentThreadId(),WM_HOTKEY,GlobalHotkey::Id,
                                 MAKELPARAM(MOD_CONTROL|MOD_ALT,'A')));
    CHECK(QTest::qWaitFor([]{return visibleOverlay()!=nullptr;},2000));
    QTest::qWait(100);
    CHECK(grabs==2);
    auto *view=visibleOverlay();
    QTest::mousePress(view,Qt::LeftButton,{},QPoint(40,50));
    QTest::mouseRelease(view,Qt::LeftButton,{},QPoint(140,120));
    CHECK(session.busy() && writes==0 && visibleOverlay()==view);
    QTest::keyClick(view,Qt::Key_C,Qt::ControlModifier);
    CHECK(!session.busy() && writes==1 && !visibleOverlay());
    for(auto *w:QApplication::topLevelWidgets()) CHECK(!w->isVisible());
    puts("Hotkey message dispatch, reentry guard and silent return passed");
    tray->activated(QSystemTrayIcon::Trigger);
    CHECK(session.busy());
    QTimer::singleShot(0,quit,&QAction::trigger);
    QTimer::singleShot(1500,&app,[&app]{app.exit(2);});
    CHECK(app.exec()==0);
    CHECK(!tray->isVisible() && !session.busy() && grabs==2);
    CHECK(RegisterHotKey(nullptr,blocker,MOD_ALT|MOD_CONTROL,'A'));
    CHECK(UnregisterHotKey(nullptr,blocker));
    puts("Quit canceled pending capture and released shortcut");
    return 0;
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    if (app.arguments().value(1)=="--second") {
        InstanceGuard guard(app.arguments().value(2));
        return guard.valid() && guard.duplicate() ? 0 : 1;
    }
    if (app.arguments().contains("--desktop-check")) return desktopChecks(app);
    if (app.arguments().contains("--keyboard-check")) return keyboardCheck();
    if (app.arguments().contains("--foreground-fixture")) return foregroundFixture();
    CHECK(app.platformName()=="offscreen");
    return sessionChecks();
}
