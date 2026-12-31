#include "app/CaptureSession.h"
#include "app/Settings.h"
#include "platform/WindowDetector.h"
#include "ui/EditorBar.h"
#include "ui/Overlay.h"
#include "ui/SettingsWindow.h"
#include "ui/PinWindow.h"
#include <QtWidgets>
#include <QtTest/QTest>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} } while(false)

template<class T> static T *visible()
{
    for(auto *w:QApplication::topLevelWidgets())
        if(w->isVisible()) if(auto *t=dynamic_cast<T*>(w)) return t;
    return nullptr;
}

static void hover(Overlay &o,QPoint point)
{
    QMouseEvent e(QEvent::MouseMove,point,o.mapToGlobal(point),Qt::NoButton,{},{});
    QApplication::sendEvent(&o,&e);
}

static int interactions(double d)
{
    QImage frame(QSize(960,600)*d,QImage::Format_RGB32);
    for(int y=0;y<frame.height();++y) for(int x=0;x<frame.width();++x)
        frame.setPixel(x,y,qRgb(x%256,y%256,32));
    for(bool quick:{false,true}) {
        Overlay o(frame,quick);
        o.resize(960,600);
        QRect front(-10,15,510,355);
        o.setAssist(true,true,true,{{front},{frame.rect()}});
        o.show();
        QApplication::processEvents();
        int copies=0;
        QObject::connect(&o,&Overlay::copyRequested,[&]{++copies;});
        hover(o,{70,100});
        QTest::mouseClick(&o,Qt::LeftButton,{},QPoint(70,100));
        CHECK(o.selection()==frame.copy(front.intersected(frame.rect())) && copies==int(quick));

        Overlay v(frame,quick);
        v.resize(960,600);
        v.setAssist(true,true,true,{{frame.rect()}});
        v.show();
        QApplication::processEvents();
        for(QPoint p:{QPoint(0,0),QPoint(959,0),QPoint(0,599),QPoint(959,599),QPoint(310,300)}) {
            hover(v,p);
            QImage rendered(v.size(),QImage::Format_RGB32);
            v.render(&rendered);
            auto center=p+QPoint(p.x()==959?-75:75,p.y()==599?-75:75);
            QPoint source(p.x()==959?frame.width()-1:qFloor(p.x()*d),
                          p.y()==599?frame.height()-1:qFloor(p.y()*d));
            CHECK(rendered.pixel(center)==frame.pixel(source));
        }
        int count=0;
        QObject::connect(&v,&Overlay::copyRequested,[&]{++count;v.copyFailed();});
        QTest::mousePress(&v,Qt::LeftButton,{},QPoint(40,40));
        hover(v,{440,340});
        QTest::mouseRelease(&v,Qt::LeftButton,{},QPoint(440,340));
        CHECK(v.selection()==frame.copy(QRect(40*d,40*d,400*d,300*d)));
        CHECK(count==int(quick));
        auto dbl=[&](QPoint p) {
            QTest::mouseClick(&v,Qt::LeftButton,{},p);
            QTest::mouseDClick(&v,Qt::LeftButton,{},p);
            QTest::mouseRelease(&v,Qt::LeftButton,{},p);
        };
        dbl({200,180});
        CHECK(count==int(quick)+1);
        dbl({40,40});
        CHECK(count==int(quick)+1);
        auto *bar=v.findChild<EditorBar*>();
        CHECK(bar);
        bar->select(Tool::Text);
        QTest::mouseClick(&v,Qt::LeftButton,{},QPoint(80,110));
        auto *field=v.findChild<QPlainTextEdit*>();
        CHECK(field);
        field->setPlainText("hello");
        QTest::keyClick(field,Qt::Key_Return,Qt::ControlModifier);
        bar->select(Tool::Move);
        dbl({83,113});
        CHECK(count==int(quick)+1);
        bool editing=false;
        for(auto *f:v.findChildren<QPlainTextEdit*>()) editing|=f->isVisible();
        CHECK(editing);
    }
    return 0;
}

static int nativeCheck()
{
    auto *screen=QApplication::primaryScreen();
    auto size=screen->size()*screen->devicePixelRatio();
    QWidget test(nullptr,Qt::WindowStaysOnTopHint|Qt::FramelessWindowHint);
    test.setAttribute(Qt::WA_ShowWithoutActivating);
    test.setGeometry(45,45,232,142);
    test.show();
    CHECK(QTest::qWaitForWindowExposed(&test));
    const auto before=WindowDetector::snapshot(size);
    const auto bounds=test.windowHandle()->geometry();
    bool found=false;
    for(auto r:before) if((r.bounds.size()-bounds.size()*screen->devicePixelRatio()).isNull() &&
        (r.bounds.topLeft()-bounds.topLeft()*screen->devicePixelRatio()).manhattanLength()<3) found=true;
    CHECK(found);
    CHECK(Desktop::stackingOrder().contains(test.winId()));
    Desktop::hideForCapture(test);
    Desktop::syncHiddenWindows();
    CHECK(!test.isVisible());
    QImage canvas(size,QImage::Format_RGB32);
    canvas.fill(Qt::yellow);
    auto original=canvas;
    if (auto stamp=Desktop::freezePointer()) stamp(canvas);
    printf("cursor pixels changed: %d\n",canvas!=original);
    return 0;
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    if(app.platformName()=="windows" && app.arguments().contains("--desktop-check")) return nativeCheck();
    CHECK(app.platformName()=="offscreen");
    CHECK(!interactions(app.primaryScreen()->devicePixelRatio()));
    if (app.arguments().contains("--bench")) {
        QImage frame(1920,1080,QImage::Format_RGB32);
        frame.fill(Qt::blue);
        auto target=frame.copy();
        for (bool enabled:{false,true}) {
            QElapsedTimer timer;
            timer.start();
            for(int i=0;i<24;++i) {
                Overlay v(frame);
                v.resize(frame.size());
                v.setAssist(enabled,enabled,true,{});
                v.render(&target);
            }
            const auto first=timer.nsecsElapsed()/24000;
            Overlay v(frame);
            v.resize(frame.size());
            v.setAssist(enabled,enabled,true,{});
            QTest::mousePress(&v,Qt::LeftButton,{},QPoint(50,50));
            timer.restart();
            for(int i=0;i<80;++i) {
                hover(v,{600+i,400+i});
                v.render(&target);
            }
            printf("assist=%d first_us=%lld drag_us=%lld\n",enabled,first,timer.nsecsElapsed()/80000);
        }
    }
    QTemporaryDir dir(QDir::currentPath()+"/assist-XXXXXX");
    CHECK(dir.isValid());
    auto file=dir.filePath("settings.json"),ini=dir.filePath("mock.ini");
    const auto backend=GlobalHotkey::Backend::Isolated;
    Settings s(file,ini,backend);
    SettingsWindow window(&s);
    window.openPage(SettingsWindow::Capture);
    for(auto name:{"includeCursor","guides","magnifier","snapEdges","detectWindows","hidePins","doubleCopy"}) {
        auto *toggle=window.findChild<QAbstractButton*>(name);
        bool enabled=QString(name)=="doubleCopy" || QString(name)=="detectWindows" || QString(name)=="snapEdges";
        CHECK(toggle && toggle->isChecked()==enabled);
        toggle->click();
    }
    window.close();
    Settings saved(file,ini,backend);
    const auto p=saved.get();
    CHECK(p.includeCursor && p.guides && p.magnifier && !p.detectWindows && !p.snapEdges && p.hidePins && !p.doubleCopy);
    QImage image(640,400,QImage::Format_RGB32);
    image.fill(Qt::cyan);
    bool fail=false,hidden=false;
    int copied=0;
    CaptureSession session([&](QScreen*){
        hidden=!visible<PinWindow>();
        return fail?QImage():image;
    },[&](const QImage&){++copied;return true;});
    session.setSettings(&saved);
    auto start=[&]() -> Overlay* {
        session.start(0);
        if (!QTest::qWaitFor([&]{return !session.busy() || visible<Overlay>();},1000)) return nullptr;
        return visible<Overlay>();
    };
    auto select=[&](){
        auto *o=start();
        if(o) {
            QTest::mousePress(o,Qt::LeftButton,{},QPoint(20,20));
            QTest::mouseRelease(o,Qt::LeftButton,{},QPoint(310,210));
        }
        return o;
    };
    auto makePin=[&](){
        if(auto *o=select())QTest::keyClick(o,Qt::Key_T,Qt::ControlModifier);
        return visible<PinWindow>();
    };
    auto *manual=makePin();
    CHECK(manual);
    session.togglePins();
    auto *pin=makePin();
    CHECK(pin && pin!=manual && !manual->isVisible());
    auto *o=select();
    CHECK(o && hidden && !pin->isVisible());
    QTest::mouseDClick(o,Qt::LeftButton,{},QPoint(120,100));
    QTest::mouseRelease(o,Qt::LeftButton,{},QPoint(120,100));
    CHECK(!copied && session.busy());
    QTest::keyClick(o,Qt::Key_C,Qt::ControlModifier);
    CHECK(copied==1 && pin->isVisible() && !manual->isVisible());
    o=start();
    CHECK(o && hidden);
    o->reject();
    CHECK(pin->isVisible() && !manual->isVisible());
    fail=true;
    CHECK(!start() && hidden && pin->isVisible() && !manual->isVisible());
    fail=false;
    o=start();
    CHECK(o && hidden);
    delete pin;
    o->reject();
    CHECK(!visible<PinWindow>() && session.pinsHidden());
    session.togglePins();
    CHECK(manual->isVisible());
    manual->showMinimized();
    o=start();
    CHECK(o && manual->isMinimized() && manual->isVisible());
    o->reject();
    CHECK(manual->isMinimized());
    manual->showNormal();
    CHECK(saved.apply(Preferences{}).isEmpty());
    Settings reset(file,ini,backend);
    auto defaults=reset.get();
    CHECK(!defaults.includeCursor && !defaults.hidePins && !defaults.magnifier &&
          !defaults.guides && defaults.detectWindows && defaults.snapEdges && defaults.doubleCopy);
    return 0;
}
