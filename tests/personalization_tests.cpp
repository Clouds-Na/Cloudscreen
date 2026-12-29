#include "app/TrayController.h"
#include "ui/PinWindow.h"
#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include <QtWidgets>
#include <QtTest/QTest>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)

template<class T> T *visible(){
    for(auto *w:QApplication::topLevelWidgets())
        if(w->isVisible())if(auto *v=dynamic_cast<T*>(w))return v;
    return nullptr;
}

static bool crop(){
    if(!QTest::qWaitFor([]{return visible<Overlay>()!=nullptr;},1500))return false;
    auto *w=visible<Overlay>();
    QTest::mousePress(w,Qt::LeftButton,{},QPoint(40,75));
    QTest::mouseMove(w,QPoint(340,265));
    QTest::mouseRelease(w,Qt::LeftButton,{},QPoint(340,265));
    return true;
}

static bool saveTo(QWidget *w,QString folder,QString name){
    QTest::keyClick(w,Qt::Key_S,Qt::ControlModifier);
    auto *d=visible<QFileDialog>();
    if(!d)return false;
    d->setDirectory(folder);
    d->selectFile(name);
    static_cast<QDialog*>(d)->accept();
    return !visible<QFileDialog>();
}

static int checkPin(bool native)
{
    QImage im(360,210,QImage::Format_RGB32);im.fill(Qt::green);
    PinWindow a(im);
    a.setAttribute(Qt::WA_DeleteOnClose,false);
    a.present(a.screen()->availableGeometry(),{55,70},false);
    int copies=0;
    QObject::connect(&a,&PinWindow::copyRequested,[&]{++copies;});
    auto size=a.size();
    for(int step:{5,10,15,20,25,50}){
        a.setBehavior(65,step,true);
        QApplication::processEvents();
#ifdef Q_OS_WIN
        if(native){
            BYTE alpha=0;DWORD flags=0;
            CHECK(GetLayeredWindowAttributes((HWND)a.winId(),nullptr,&alpha,&flags));
            CHECK((flags&LWA_ALPHA) && qAbs(int(alpha)-166)<=2);
        }
#endif
        QPoint anchor(40,40),pos=a.mapToGlobal(anchor);
        QWheelEvent wheel(anchor,pos,{},QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(&a,&wheel);
        auto factor=1+step/100.;
        CHECK(qAbs(a.width()-size.width()*factor)<=1);
        CHECK((a.mapToGlobal(anchor*factor)-pos).manhattanLength()<=2);
        QTest::mouseDClick(&a,Qt::LeftButton,{},anchor);
        CHECK(a.width()>size.width());
        a.setBehavior(65,step,false);
        QTest::mouseDClick(&a,Qt::LeftButton,{},anchor);
        CHECK(a.size()==size && a.image()==im);
    }
    CHECK(copies==6);
    return 0;
}

int main(int argc,char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    const bool native=app.platformName()=="windows" && app.arguments().contains("--desktop-check");
    CHECK(native || app.platformName()=="offscreen");
    CHECK(checkPin(native)==0);
    if(native){
        QTemporaryDir fixture(QDir::currentPath()+"/native-p1-XXXXXX");
        CHECK(fixture.isValid());
        app.setApplicationVersion("3.0.0");
        Settings prefs(fixture.filePath("settings.json"),fixture.filePath("mock.ini"),GlobalHotkey::Backend::Isolated);
        CHECK(prefs.retry().isEmpty());
        SettingsWindow settings(&prefs);
        for(int i=0;i<SettingsWindow::PageCount;++i){
            settings.openPage(i);
            QTest::qWait(50);
            CHECK(settings.grab().save(QString("p1-settings-%1.png").arg(i)));
        }
        return 0;
    }
    QTemporaryDir root(QDir::currentPath()+"/p1-XXXXXX");
    CHECK(root.isValid());
    QDir dir(root.path());
    CHECK(dir.mkdir("auto") && dir.mkdir("manual"));
    const auto path=root.filePath("settings.json"),ini=root.filePath("mock.ini");
    const auto folder=root.filePath("auto"),manual=root.filePath("manual");
    Settings s(path,ini,GlobalHotkey::Backend::Isolated);
    int copies=0,warnings=0;
    bool rejectCopy=false;
    QImage image;
    CaptureSession session([](QScreen *screen){
        QImage f(screen->size(),QImage::Format_RGB32); f.fill(Qt::white); return f;
    },[&](const QImage &im){if(rejectCopy)return false;++copies;image=im;return true;});
    QObject::connect(&session,&CaptureSession::outputWarning,[&]{++warnings;});
    TrayController tray(session,&s);
    auto *icon=tray.findChild<QSystemTrayIcon*>();
    auto *menu=icon->contextMenu();
    auto p=s.get();p.folder=folder;
    CHECK(s.apply(p).isEmpty() && s.retry().isEmpty());
    menu->findChild<QAction*>("settings")->trigger();
    auto *window=visible<SettingsWindow>();CHECK(window);
    auto click=[&](QString id){window->findChild<QAbstractButton*>(id)->click();};
    auto combo=[&](QString id,int n){window->findChild<QComboBox*>(id)->setCurrentIndex(n);};
    combo("trayClick",2);combo("mosaic",2);combo("zoomStep",5);combo("doubleClick",1);
    click("showDimensions");click("rememberTool");click("autoSave");click("copyAfterSave");
    window->findChild<QSlider*>("shadeTransparency")->setValue(100);
    window->findChild<QSlider*>("pinOpacity")->setValue(65);
    auto fields=window->findChildren<QKeySequenceEdit*>();
    CHECK(fields.size()==ActionCount && fields[TogglePins]->keySequence().isEmpty());
    fields[TogglePins]->setKeySequence(QKeySequence("Ctrl+Alt+Shift+F17"));
    window->close();
    Settings loaded(path,ini,GlobalHotkey::Backend::Isolated);
    p=loaded.get();
    CHECK(p.autoSave && p.copyAfterSave && p.trayClick==QuickCapture && !p.showDimensions);
    CHECK(p.rememberTool && p.mosaic==32 && p.shadeTransparency==100);
    CHECK(p.zoomStep==50 && p.doubleClickCopies && p.pinOpacity==65);
    CHECK(p.keys[TogglePins]==QKeySequence("Ctrl+Alt+Shift+F17"));
    p.autoSave=false;p.defaultColor=QColor("#9263ad");p.rememberColor=false;
    CHECK(s.apply(p).isEmpty());
    for(bool fast:{false,true})for(auto act:{DefaultCapture,QuickCapture,EditCapture}){
        p.quick=fast;p.trayClick=act;
        CHECK(s.apply(p).isEmpty());
        for(bool left:{true,false}){
            if(left)icon->activated(QSystemTrayIcon::Trigger);else s.hotkeys.requested(DefaultCapture);
            CHECK(crop());
            const bool quick=left && act!=DefaultCapture?act==QuickCapture:fast;
            CHECK(session.busy()!=quick);
            if(!quick)visible<Overlay>()->reject();
        }
    }
    session.start(0);
    CHECK(crop());
    auto *v=visible<Overlay>();
    auto *bar=v->findChild<EditorBar*>();
    CHECK(bar && bar->color==p.defaultColor && bar->blockSize==32);
    CHECK(bar->findChild<QToolButton*>("customColor")->isChecked());
    CHECK(v->grab().toImage().pixelColor(4,4)==QColor(Qt::white));
    const auto normal=v->grab().toImage();
    v->outputFailed("error");CHECK(v->grab().toImage()!=normal);
    bar->findChild<QToolButton*>("arrow")->click();
    QTest::keyClick(v,Qt::Key_Space);
    CHECK(bar->tool==Tool::Move && s.get().lastTool=="arrow");v->reject();
    session.start(0);CHECK(crop());v=visible<Overlay>();
    CHECK(v->findChild<EditorBar*>()->tool==Tool::Arrow);
    auto expected=v->selection();
    QTest::keyClick(v,Qt::Key_T,Qt::ControlModifier);
    auto *pin=visible<PinWindow>();CHECK(pin && pin->image()==expected);
    app.clipboard()->setImage(expected);CHECK(session.pinClipboard());
    auto *toggle=menu->findChild<QAction*>("togglePins");CHECK(toggle);
    auto geom=pin->geometry();
    toggle->trigger();CHECK(session.pinsHidden() && !visible<PinWindow>());
    CHECK(session.pinClipboard());
    auto *fresh=visible<PinWindow>();CHECK(fresh);
    s.hotkeys.requested(TogglePins);
    CHECK(!session.pinsHidden() && pin->isVisible() && fresh->isVisible() && pin->geometry()==geom);
    fresh->hide();toggle->trigger();pin->close();
    app.sendPostedEvents(nullptr,QEvent::DeferredDelete);
    toggle->trigger();CHECK(!fresh->isVisible());
    fresh->show();
    int expectedFiles=0;
    auto fileCount=[&]{return QDir(folder).entryList({"*.png"},QDir::Files).size();};
    for(bool automatic:{false,true})for(bool alsoCopy:{false,true}){
        p=s.get();p.autoSave=automatic;p.copyAfterSave=alsoCopy;
        CHECK(s.apply(p).isEmpty());
        int baseline=copies;
        for(bool quick:{true,false}){
            session.start(0,quick);CHECK(crop());
            if(!quick)QTest::keyClick(visible<Overlay>(),Qt::Key_C,Qt::ControlModifier);
            CHECK(!session.busy());
            if(automatic)++expectedFiles;
            CHECK(QTest::qWaitFor([&]{return fileCount()==expectedFiles;},3000));
        }
        CHECK(copies==baseline+2);
        session.start(0);CHECK(crop());
        auto name=QString("shot-%1-%2.png").arg(automatic).arg(alsoCopy);
        CHECK(saveTo(visible<Overlay>(),manual,name));
        CHECK(QTest::qWaitFor([&]{return !session.busy();},3000));
        CHECK(copies==baseline+2+int(alsoCopy) && s.get().lastFolder==manual);
        CHECK(saveTo(fresh,manual,"pin-"+name));
        CHECK(QTest::qWaitFor([&]{return fresh->cursor().shape()==Qt::OpenHandCursor;},3000));
        CHECK(copies==baseline+2+2*int(alsoCopy) && fileCount()==expectedFiles);
        CHECK(QImage(QDir(manual).filePath("pin-"+name)).convertToFormat(QImage::Format_RGB32)==fresh->image().convertToFormat(QImage::Format_RGB32));
        session.start(0);CHECK(crop());visible<Overlay>()->reject();
        session.start(0);CHECK(crop());QTest::keyClick(visible<Overlay>(),Qt::Key_T,Qt::ControlModifier);
        CHECK(fileCount()==expectedFiles && copies==baseline+2+2*int(alsoCopy));
    }
    rejectCopy=true;session.start(0,true);CHECK(crop());
    CHECK(session.busy());visible<Overlay>()->reject();
    session.start(0);CHECK(crop());
    CHECK(saveTo(visible<Overlay>(),manual,"partial.png"));
    CHECK(QTest::qWaitFor([&]{return !session.busy();},3000));
    CHECK(warnings==1 && fileCount()==expectedFiles && QFileInfo::exists(manual+"/partial.png"));
    rejectCopy=false;
    CHECK(dir.mkdir("vanish"));p=s.get();p.folder=root.filePath("vanish");
    CHECK(s.apply(p).isEmpty() && dir.rmdir("vanish"));
    int old=copies;session.start(0,true);CHECK(crop());
    CHECK(QTest::qWaitFor([&]{return warnings==2;},3000));
    CHECK(copies==old+1 && !session.busy());
    CHECK(PngSaver::writeNew(folder,"same",expected).isEmpty());
    QImage other=expected;other.fill(Qt::black);
    CHECK(PngSaver::writeNew(folder,"same",other).isEmpty());
    CHECK(QImage(folder+"/same.png").pixelColor(1,1)==Qt::white);
    CHECK(QImage(folder+"/same_1.png").pixelColor(1,1)==Qt::black);
    p=s.get();p.folder=folder;
    CHECK(s.apply(p).isEmpty());
    const int before=fileCount();
    int refused=0;
    {
        PngSaver queue;
        queue.settings=&s;
        QObject::connect(&queue,&PngSaver::automaticFinished,[&](const QString &error){
            if(!error.isEmpty())++refused;
        });
        for(int i=0;i<17;++i)queue.queueAutoSave(expected);
        CHECK(refused==1);
    }
    CHECK(fileCount()==before+16);
    CHECK(s.apply({},true).isEmpty());
    Settings reset(path,ini,GlobalHotkey::Backend::Isolated);
    CHECK(!reset.get().autoSave && !reset.get().copyAfterSave && reset.get().pinOpacity==100 &&
          reset.get().lastTool.isEmpty() && reset.get().keys[TogglePins].isEmpty());
    tray.shutdown();
    puts("PASS P1 settings, routing, style, pins, 4 output combinations, partial failures and reset");
    return 0;
}
