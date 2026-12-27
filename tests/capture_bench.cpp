#include "app/TrayController.h"
#include "ui/Overlay.h"
#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QMenu>
#include <QScreen>
#include <QtTest/QTest>
#include <windows.h>
#include <psapi.h>
#include <cstdio>

// Run manually. Native mode only checks a controlled, solid desktop in memory.
// Stress mode requires Qt's offscreen plugin and uses its private clipboard.
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Failed %d: %s\n",__LINE__,#x);return 1;} } while(false)
class Probe : public QApplication {
public:
    using QApplication::QApplication;
    QElapsedTimer timer;
    QEventLoop loop;
    QPointer<Overlay> view;
    double first=-1, paint=0;
    double ms() const {return timer.nsecsElapsed()/1.e6;}
    bool notify(QObject *o,QEvent *e) override {
        if (e->type()!=QEvent::Paint || first>=0 || !dynamic_cast<Overlay*>(o))
            return QApplication::notify(o,e);
        auto begin=ms();
        bool ok=QApplication::notify(o,e);
        first=ms();
        paint=first-begin;
        view=static_cast<Overlay*>(o);
        loop.quit();
        return ok;
    }
};

static void memory(int i)
{
    PROCESS_MEMORY_COUNTERS_EX m{};
    auto process=GetCurrentProcess();
    GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m));
    DWORD handles=0;
    GetProcessHandleCount(process,&handles);
    printf("mem %d ws=%.2f private=%.2f peak=%.2f handles=%lu gdi=%lu user=%lu\n",i,
           m.WorkingSetSize/1048576.,m.PrivateUsage/1048576.,m.PeakWorkingSetSize/1048576.,
           handles,GetGuiResources(process,0),GetGuiResources(process,1));
}

static double cpuMs()
{
    FILETIME created, exited, kernel, user;
    GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user);
    auto ticks=[](FILETIME v){return double(v.dwHighDateTime)*4294967296. + v.dwLowDateTime;};
    return (ticks(kernel)+ticks(user))/10000.;
}

static int idleCheck(Probe &app)
{
    CHECK(QSystemTrayIcon::isSystemTrayAvailable());
    CaptureSession session;
    TrayController controller(session);
    controller.start(true);
    QTimer::singleShot(1500,&app,[&]{
        memory(0);
        app.timer.start();
        QTimer::singleShot(20000,Qt::PreciseTimer,&app,[&,cpu=cpuMs()]{
            printf("wall_ms=%.2f cpu_ms=%.2f\n",app.ms(),cpuMs()-cpu);
            memory(20);
            app.quit();
        });
    });
    return app.exec();
}

int main(int argc,char **argv)
{
    setbuf(stdout,nullptr);
    Probe app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    if(app.arguments().contains("--idle")) return idleCheck(app);
    bool native=app.arguments().contains("--desktop");
    CHECK(app.platformName()==(native?"windows":"offscreen"));
    auto *screen=app.primaryScreen();
    CHECK(screen);
    const int count=native ? 16 : 1000;
    const int delay=app.arguments().value(2,QString::number(CaptureSession::MenuDelayMs)).toInt();
    printf("screen %dx%d dpr=%.3f menu_delay=%d\n",screen->size().width(),screen->size().height(),screen->devicePixelRatio(),delay);
    const QColor color("#061123");
    QWidget bg(nullptr,Qt::WindowStaysOnTopHint|Qt::FramelessWindowHint);
    QMenu menu;
    menu.addAction("C_Screen");
    QImage synthetic;
    if(native) {
        bg.setStyleSheet("background:#061123");
        bg.setScreen(screen);
        bg.showFullScreen();
        CHECK(QTest::qWaitForWindowExposed(&bg));
        QTest::qWait(300);
    } else {
        synthetic=QImage(2560,1440,QImage::Format_RGB32);
        synthetic.fill(color);
    }
    double begin=0,grab=0;
    int copies=0,errors=0,artifacts=0;
    CaptureSession session([&](QScreen *s){
        begin=app.ms();
        QImage frame=native ? Desktop::capture(s) : synthetic.copy();
        grab=app.ms()-begin;
        return frame;
    },[&](const QImage &image){
        ++copies;
        if (!native) return Desktop::copy(image) && app.clipboard()->image()==image;
        for(int y=0;y<image.height();y+=8)
            for(int x=0;x<image.width();x+=8)
                if(image.pixelColor(x,y)!=color) {++artifacts;return true;}
        return true;
    });
    QObject::connect(&session,&CaptureSession::completed,[&](const QString&,bool error){errors+=error;});
    memory(0);
    for (int i=1;i<=count;++i) {
        bool popup=native && !(i%2);
        if(popup) {
            menu.popup(screen->geometry().center());
            QTest::qWait(130);
            CHECK(menu.isVisible());
            menu.hide();
        }
        app.first=-1;
        app.timer.start();
        session.start(popup ? delay : 0, true);
        QTimer guard;
        guard.setSingleShot(true);
        QObject::connect(&guard,&QTimer::timeout,&app.loop,&QEventLoop::quit);
        guard.start(3000);
        app.loop.exec();
        CHECK(app.view && app.first>=0);
        if(native) QTest::qWait(100);
        if(!native && i%4==0) QTest::keyClick(app.view,Qt::Key_Escape);
        else {
            auto *w=app.view.data();
            QTest::mousePress(w,Qt::LeftButton,{},QPoint(20,20));
            if(native || i<=10) {
                w->repaint();
                auto t=app.ms();
                for(int j=0;j<12;++j) {
                    QPointF pos(w->width()/2+j*6,w->height()/2+j*4);
                    QMouseEvent move(QEvent::MouseMove,pos,pos,Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
                    QApplication::sendEvent(w,&move);
                    QCoreApplication::sendPostedEvents(w,QEvent::UpdateRequest);
                }
                printf("%s delay=%.2f grab=%.2f window=%.2f paint=%.2f total=%.2f drag=%.3f\n",
                       popup?"menu":"direct",begin,grab,app.first-begin-grab-app.paint,app.paint,app.first,(app.ms()-t)/12);
            }
            QTest::mouseRelease(w,Qt::LeftButton,{},w->rect().bottomRight()-QPoint(20,20));
        }
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        CHECK(!session.busy() && !app.view && !errors);
        if(native) QTest::qWait(110);
        if(native || i==1 || i%100==0) memory(i);
    }
    bg.hide();
    printf("copies=%d cancel=%d mismatches=%d\n",copies,count-copies,artifacts);
    CHECK(copies==(native?count:count*3/4) && artifacts==0);
}
