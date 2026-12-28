#include "app/TrayController.h"
#include "ui/EditorBar.h"
#include "ui/Overlay.h"
#include "ui/PinWindow.h"
#include <QtWidgets>
#include <QtTest/QTest>
#include <windows.h>
#include <cstdio>

#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(false)

template<typename T> T *visible(){
    for(auto *w:QApplication::topLevelWidgets())if(w->isVisible())
        if(auto *v=dynamic_cast<T*>(w))return v;
    return nullptr;
}

static bool writeFile(QString path,QByteArray data){
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data)==data.size();
}

static int desktop(QString file,QString ini)
{
    Settings s(file,ini);
    auto config=s.get();
    auto key=[](int n){return QKeySequence(QString("Ctrl+Shift+Alt+F%1").arg(n));};
    config.keys={key(13),key(14),key(15),key(16),key(19)};
    CHECK(s.apply(config).isEmpty());
    CHECK(s.hotkeys.active()==config.keys);
    auto id=s.hotkeys.idFor(DefaultCapture);
    const auto mods=MOD_ALT|MOD_CONTROL|MOD_SHIFT;
    CHECK(RegisterHotKey(nullptr,0x3200,mods,VK_F18));
    auto fail=config;
    fail.keys[0]=key(17);
    fail.keys[TogglePins]=key(18);
    CHECK(!s.apply(fail).isEmpty());
    CHECK(s.hotkeys.active()==config.keys && Settings(file,ini).get().keys==config.keys);
    CHECK(RegisterHotKey(nullptr,0x3201,mods,VK_F17));
    CHECK(UnregisterHotKey(nullptr,0x3201));
    CHECK(UnregisterHotKey(nullptr,0x3200));
    auto handle=CreateFileW(QDir::toNativeSeparators(file).toStdWString().c_str(),GENERIC_READ,
                            FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    CHECK(handle!=INVALID_HANDLE_VALUE);
    auto error=s.apply(fail);
    CloseHandle(handle);
    CHECK(!error.isEmpty() && s.hotkeys.active()==config.keys);
    std::swap(config.keys[0],config.keys[1]);
    CHECK(s.apply(config).isEmpty() && s.hotkeys.idFor(EditCapture)==id);
    Action result=ActionCount;
    QObject::connect(&s.hotkeys,&GlobalHotkey::requested,[&](Action a){result=a;});
    CHECK(PostThreadMessageW(GetCurrentThreadId(),WM_HOTKEY,id,MAKELPARAM(mods,VK_F13)));
    CHECK(QTest::qWaitFor([&]{return result==EditCapture;},1000));
    config.keys={};
    CHECK(s.apply(config).isEmpty());
    CHECK(RegisterHotKey(nullptr,0x3202,mods,VK_F13));
    CHECK(UnregisterHotKey(nullptr,0x3202));
    puts("PASS Windows hotkey registration, conflict, rollback, swap, dispatch, clear");
    return 0;
}

int main(int argc,char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    QTemporaryDir dir(QDir::currentPath()+"/settings-XXXXXX");
    CHECK(dir.isValid());
    QString file=dir.filePath("用户 设置.json"),ini=dir.filePath("mock.ini");
    if(app.arguments().contains("--desktop-check"))return desktop(file,ini);
    CHECK(app.platformName()=="offscreen");
    CHECK(writeFile(file,"{"));
    Settings damaged(file,ini);
    CHECK(!damaged.loadWarning().isEmpty() && !QFileInfo::exists(file));
    CHECK(writeFile(file,R"({"version":2})"));
    Settings future(file,ini);
    CHECK(!future.apply(Preferences()).isEmpty());
    CHECK(writeFile(file,R"({"quick":"true","annotation":{"width":66,"fontSize":0},"hotkeys":{"default":"","pin":""}})"));
    Settings s(file,ini,GlobalHotkey::Backend::Isolated);
    CHECK(!s.get().quick && s.get().width==4 && s.get().fontSize==28);
    CHECK(s.get().keys[0].isEmpty() && s.get().keys[3].isEmpty());
    CHECK(s.login.state()==LoginStart::Off);
    int copies=0;
    CaptureSession session([](QScreen *screen){
        QImage im(screen->size(),QImage::Format_RGB32);im.fill(Qt::white);return im;
    },[&](const QImage &im){++copies;return !im.isNull();});
    TrayController tray(session,&s);
    auto *icon=tray.findChild<QSystemTrayIcon*>();
    auto *menu=icon->contextMenu();
    menu->findChild<QAction*>("settings")->trigger();
    auto *window=visible<SettingsWindow>();
    CHECK(window);
    auto *quick=window->findChild<QAbstractButton*>("quickMode");
    quick->click();
    CHECK(s.get().quick && Settings(file,ini).get().quick);
    auto *startup=window->findChild<QAbstractButton*>("startup");
    startup->click();
    CHECK(s.login.state()==LoginStart::Current);
    startup->click();
    CHECK(s.login.state()==LoginStart::Off);
    auto fields=window->findChildren<QKeySequenceEdit*>();
    CHECK(fields.size()==ActionCount);
    fields[0]->setKeySequence(QKeySequence("Ctrl+Alt+J"));
    CHECK(menu->findChild<QAction*>("quick")->text().contains("Ctrl+Alt+J"));
    fields[1]->setKeySequence(QKeySequence("Ctrl+Alt+J"));
    CHECK(fields[1]->keySequence().isEmpty() && !window->findChild<QLabel*>("conflict")->isHidden());
    fields[1]->setKeySequence(QKeySequence("F12"));
    CHECK(s.get().keys[1].isEmpty() && fields[1]->keySequence().isEmpty());
    CHECK(!window->findChild<QLabel*>("conflict")->isHidden());
    auto p=s.get();
    p.keys[0]=QKeySequence("Ctrl+Alt+J");p.keys[1]=p.keys[0];
    CHECK(!s.apply(p).isEmpty());
    window->close();
    auto drag=[&]()->Overlay*{
        if(!QTest::qWaitFor([]{return visible<Overlay>()!=nullptr;},1000))return nullptr;
        auto *v=visible<Overlay>();
        QTest::mousePress(v,Qt::LeftButton,{},QPoint(40,40));
        QTest::mouseMove(v,QPoint(330,210));
        QTest::mouseRelease(v,Qt::LeftButton,{},QPoint(330,210));
        return v;
    };
    icon->activated(QSystemTrayIcon::Trigger);
    CHECK(drag() && !session.busy() && copies==1);
    menu->findChild<QAction*>("capture")->trigger();
    auto *v=drag(); CHECK(v && session.busy());
    auto *bar=v->findChild<EditorBar*>(); CHECK(bar);
    for(auto name:{"#2563eb","width7","size42"})
        bar->findChild<QToolButton*>(name)->click();
    v->reject();
    Settings restart(file,ini);
    CHECK(restart.get().color==QColor("#2563eb") && restart.get().fontSize==42 && restart.get().width==7);
    p=s.get(); p.quick=false;p.rememberSize=false;
    CHECK(s.apply(p).isEmpty());
    CHECK(menu->findChild<QAction*>("capture")->text().contains("Ctrl+Alt+J"));
    CHECK(!menu->findChild<QAction*>("quick")->text().contains("Ctrl+Alt+J"));
    icon->activated(QSystemTrayIcon::Trigger);
    v=drag();CHECK(v && session.busy());
    bar=v->findChild<EditorBar*>();
    CHECK(bar && bar->color==QColor("#2563eb") && bar->fontSize==28 && bar->stroke==7);
    CHECK(bar->findChild<QToolButton*>("width7")->isChecked());
    v->reject();
    menu->findChild<QAction*>("quick")->trigger();
    CHECK(drag() && !session.busy() && copies==2);
    p=s.get();
    p.keys[1]=QKeySequence("Alt+F7");
    p.keys[2]=QKeySequence("Alt+F8");
    p.keys[3]=QKeySequence("Ctrl+Alt+K");
    CHECK(s.apply(p).isEmpty());
    s.hotkeys.requested(QuickCapture);
    CHECK(drag() && copies==3 && !session.busy());
    s.hotkeys.requested(EditCapture);
    v=drag();CHECK(v && session.busy());
    v->reject();
    s.hotkeys.requested(DefaultCapture);
    v=drag();CHECK(v && session.busy());
    v->reject();
    QImage clip(32,32,QImage::Format_RGB32);clip.fill(Qt::blue);
    app.clipboard()->setImage(clip);
    s.hotkeys.requested(PinClipboard);
    CHECK(visible<PinWindow>() && visible<PinWindow>()->image()==clip);
    visible<PinWindow>()->close();
    CHECK(QDir(dir.path()).mkdir("default"));
    CHECK(QDir(dir.path()).mkdir("last"));
    p=s.get();p.folder=dir.filePath("default");
    CHECK(s.apply(p).isEmpty() && s.initialDirectory()==p.folder);
    PngSaver saver; saver.settings=&s;
    QImage im(20,20,QImage::Format_RGB32); im.fill(Qt::red);
    bool saved=false;
    saver.choose(window,im,[&](auto result,QString){saved=result==PngSaver::Result::Saved;});
    auto *d=visible<QFileDialog>();CHECK(d);
    d->setDirectory(dir.filePath("last"));
    d->selectFile("test.png");
    static_cast<QDialog*>(d)->accept();
    CHECK(QTest::qWaitFor([&]{return saved;},3000));
    CHECK(s.initialDirectory()==dir.filePath("last") && Settings(file,ini).get().lastFolder==dir.filePath("last"));
    p=s.get();p.rememberFolder=false;
    CHECK(s.apply(p).isEmpty() && s.initialDirectory()==p.folder && s.get().lastFolder.isEmpty());
    p.folder=dir.filePath("missing");
    CHECK(!s.apply(p).isEmpty() && s.initialDirectory()==dir.filePath("default"));
    CHECK(s.setStartup(true).isEmpty());
    auto handle=CreateFileW(QDir::toNativeSeparators(file).toStdWString().c_str(),GENERIC_READ,
                            FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    CHECK(handle!=INVALID_HANDLE_VALUE);
    p=s.get();p.quick=true;
    auto error=s.apply(p);
    CloseHandle(handle);
    CHECK(!error.isEmpty() && !s.get().quick);
    {
        // Replacing an existing chord must not publish an intermediate empty key.
        const QString other=dir.filePath("reset.json");
        CHECK(writeFile(other,R"({"quick":true,"hotkeys":{"default":"Ctrl+Shift+Alt+F17","pin":""}})"));
        Settings reset(other,ini,GlobalHotkey::Backend::Isolated);
        CHECK(reset.retry().isEmpty());
        SettingsWindow ui(&reset);
        ui.openPage(1);
        auto *field=ui.findChild<QKeySequenceEdit*>();
        auto previous=reset.get().keys[0];
        QTest::keyPress(field,Qt::Key_Control);
        CHECK(reset.get().keys[0]==previous);
        QTest::keyRelease(field,Qt::Key_Control);
        QTest::keyClick(field,Qt::Key_F12);
        CHECK(reset.get().keys[0]==previous && field->keySequence()==previous);
        QTest::keyClick(field,Qt::Key_B,Qt::ControlModifier|Qt::AltModifier);
        CHECK(reset.hotkeys.active()[0]==QKeySequence("Ctrl+Alt+B"));
        QTest::keyClick(field,Qt::Key_Backspace);
        CHECK(reset.hotkeys.active()[0].isEmpty());
        ui.openPage(0);
        QPushButton *resetButton=nullptr;
        for(auto *b:ui.findChildren<QPushButton*>())
            if(b->text()=="恢复全部默认设置")resetButton=b;
        CHECK(resetButton);
        QTimer::singleShot(20,[]{
            if(auto *box=visible<QMessageBox>())box->button(QMessageBox::No)->click();
        });
        resetButton->click();
        CHECK(reset.get().quick && reset.login.state()==LoginStart::Current);
        auto locked=CreateFileW(QDir::toNativeSeparators(other).toStdWString().c_str(),GENERIC_READ,
                      FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        CHECK(locked!=INVALID_HANDLE_VALUE);
        auto message=reset.apply(Preferences(),true);
        CloseHandle(locked);
        CHECK(message.contains("保存失败") && reset.get().quick && reset.login.state()==LoginStart::Current);
        CHECK(reset.hotkeys.active()[0].isEmpty());
        auto result=reset.apply(Preferences(),true);
        if(!result.isEmpty())fprintf(stderr,"%s\n",qPrintable(result));
        CHECK(result.isEmpty());
        CHECK(!reset.get().quick && reset.get().keys==Preferences().keys && reset.login.state()==LoginStart::Off);
    }
    CHECK(s.login.restore("\"D:\\Old\\C_Screen.exe\" --autostart").isEmpty());
    CHECK(s.login.state()==LoginStart::Moved && s.setStartup(true).isEmpty());
    CHECK(s.login.restore("Other").isEmpty());
    CHECK(!s.setStartup(false).isEmpty() && s.login.state()==LoginStart::Foreign);
    CHECK(s.login.restore("").isEmpty());
    tray.shutdown();
    puts("PASS storage, mode routing, settings UI, simulated startup, annotation restore, PNG directories");
    return 0;
}
