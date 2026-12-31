#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include "app/Settings.h"
#include "core/Selection.h"
#include <QtWidgets>
#include <QtTest/QTest>
#include <cstdio>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)

static void hover(Overlay &o,QPoint point)
{
    QMouseEvent e(QEvent::MouseMove,point,o.mapToGlobal(point),Qt::NoButton,{},{});
    QApplication::sendEvent(&o,&e);
}

// All clicks are injected into the test widget. No desktop capture or clipboard.
static int interaction(double scale)
{
    const QSize view(840,560);
    QImage frame(view*scale,QImage::Format_RGB32);
    for(int y=0;y<frame.height();++y)for(int x=0;x<frame.width();++x)
        frame.setPixel(x,y,qRgb(x%255,y%255,(x+y)%250));
    auto px=[&](QPoint a,QPoint b){return pixelBounds(a,b,view,frame.size());};
    const QRect window=px({80,80},{620,500});
    const QRect pane=px({160,100},{600,460});
    const QRect block=px({240,160},{552,320});
    const QPoint p(320,240);
    for(bool quick:{true,false}){
        Overlay o(frame,quick);
        o.resize(view);
        int requests=0,copies=0;
        WindowDetector::Callback reply;
        o.setAssist(false,false,true,{{window},{frame.rect()}},true,
            [&](auto,auto,auto done){++requests;reply=done;});
        QObject::connect(&o,&Overlay::copyRequested,[&]{++copies;});
        o.show();
        QCoreApplication::processEvents();
        hover(o,p);
        CHECK(o.highlighted()==window && requests==0);
        QTest::keyClick(&o,Qt::Key_Tab);
        CHECK(o.highlighted()==window && requests==1);
        reply({window,block,pane,block,block.adjusted(-1,-1,1,1),QRect(0,0,2,2)});
        CHECK(o.highlighted()==pane);
        QTest::keyClick(&o,Qt::Key_Tab);
        CHECK(o.highlighted()==block);
        hover(o,p+QPoint(4,-3));
        CHECK(o.highlighted()==block);
        QTest::keyClick(&o,Qt::Key_Tab,Qt::ShiftModifier);
        CHECK(o.highlighted()==pane);
        QTest::keyClick(&o,Qt::Key_Backtab);
        CHECK(o.highlighted()==window);
        QTest::keyClick(&o,Qt::Key_Tab);
        QTest::keyClick(&o,Qt::Key_Tab);
        CHECK(requests==1 && o.highlighted()==block);
        QTest::mouseClick(&o,Qt::LeftButton,{},p);
        CHECK(o.selection()==frame.copy(block) && copies==int(quick));
        if(!quick){
            auto *tools=o.findChild<EditorBar*>();
            CHECK(tools);
            const auto old=tools->geometry();
            QTest::keyClick(&o,Qt::Key_Tab);
            CHECK(tools->geometry()!=old && o.selection()==frame.copy(block));
        }
    }
    for(int mode=0;mode<4;++mode){
        Overlay o(frame);
        o.resize(view);
        WindowDetector::Callback reply;
        o.setAssist(false,false,true,{{window},{frame.rect()}},true,
            [&](auto,auto,auto done){reply=done;});
        hover(o,p);
        QTest::keyClick(&o,Qt::Key_Tab);
        if(mode==0){
            hover(o,{740,400});
            reply({pane});
            CHECK(o.highlighted()==frame.rect());
        }else if(mode==1){
            QTest::mouseClick(&o,Qt::LeftButton,{},p);
            reply({pane});
            CHECK(o.selection()==frame.copy(window));
        }else if(mode==2){
            QTest::keyClick(&o,Qt::Key_Backtab);
            reply({pane});
            CHECK(o.highlighted()==window);
        }else{
            reply({});
            CHECK(o.highlighted()==window);
        }
    }
    for(bool snap:{true,false})for(bool alt:{true,false})for(bool reverse:{true,false}){
        Overlay o(frame);
        o.resize(view);
        o.setAssist(false,false,true,{{window}},snap);
        QPoint a(83,83),b(617,498);
        if(reverse)std::swap(a,b);
        auto mods=alt?Qt::AltModifier:Qt::NoModifier;
        QTest::mousePress(&o,Qt::LeftButton,mods,a);
        hover(o,b);
        if(snap){
            CHECK(o.highlighted()==window);
            QTest::keyPress(&o,Qt::Key_Alt);
            CHECK(o.highlighted()==px(a,b));
            QTest::keyRelease(&o,Qt::Key_Alt);
            CHECK(o.highlighted()==window);
        }
        QTest::mouseRelease(&o,Qt::LeftButton,mods,b);
        CHECK(o.selection()==frame.copy(snap && !alt?window:px(a,b)));
    }
    Overlay resize(frame);
    resize.resize(view);
    resize.setAssist(false,false,true,{{window}});
    QTest::mousePress(&resize,Qt::LeftButton,{},QPoint(180,200));
    QTest::mouseRelease(&resize,Qt::LeftButton,{},QPoint(400,400));
    QTest::mousePress(&resize,Qt::LeftButton,{},QPoint(400,300));
    QTest::mouseRelease(&resize,Qt::LeftButton,{},QPoint(617,300));
    CHECK(resize.selection()==frame.copy(px({180,200},{620,400})));
    return 0;
}

static int settings()
{
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    auto file=tmp.filePath("config.json");
    auto ini=tmp.filePath("test.ini");
    const auto mock=GlobalHotkey::Backend::Isolated;
    Settings fresh(file,ini,mock);
    CHECK(fresh.get().detectWindows && fresh.get().snapEdges);
    QFile json(file);
    CHECK(json.open(QIODevice::WriteOnly));
    json.write(R"({"capture":{"detectWindows":false}})");
    json.close();
    Settings old(file,ini,mock);
    CHECK(!old.get().detectWindows);
    return 0;
}

// Supply the PID of the independent Edge app fixture at 100% scale.
static int native(quint32 pid)
{
    QFile log(QCoreApplication::applicationDirPath()+"/../fixture-detail.txt");
    CHECK(log.open(QIODevice::WriteOnly));
    QTextStream info(&log);
    info<<"start "<<pid<<Qt::endl;
    auto screen=qApp->primaryScreen();
    auto ratio=screen->devicePixelRatio();
    auto size=screen->size()*ratio;
    const auto snapshot=WindowDetector::snapshot(size);
    for(const auto &target:snapshot){
        if(!pid || target.pid!=pid || target.bounds.width()<600)continue;
        info<<"found "<<target.bounds.width()<<"x"<<target.bounds.height()<<Qt::endl;
        QImage frame(size,QImage::Format_RGB32);
        frame.fill(Qt::white);
        Overlay o(frame);
        o.setAttribute(Qt::WA_ShowWithoutActivating);
        o.setWindowFlag(Qt::WindowTransparentForInput);
        o.setWindowFlag(Qt::WindowDoesNotAcceptFocus);
        o.setWindowOpacity(.04);
        o.setGeometry(screen->geometry());
        QList<QRect> seen;
        bool ready=false;
        o.setAssist(false,false,true,{target},true,[&](auto w,auto owner,auto done){
            WindowDetector::query(w,owner,[&,done](QList<QRect> regions){
                seen=regions;ready=true;done(regions);
            });
        });
        o.showFullScreen();
        CHECK(QTest::qWaitForWindowExposed(&o));
        info<<"exposed"<<Qt::endl;
        QPoint pos=(target.bounds.topLeft()+QPoint(270,155))/ratio;
        hover(o,pos);
        QElapsedTimer t;t.start();
        QTest::keyClick(&o,Qt::Key_Tab);
        info<<"pressed"<<Qt::endl;
        auto elapsed=t.elapsed();
        CHECK(QTest::qWaitFor([&]{return ready;},2400));
        info<<"DPR "<<ratio<<" elapsed "<<elapsed<<" total "<<t.elapsed()<<" count "<<seen.size()<<Qt::endl;
        for(auto box:seen)info<<box.width()<<"x"<<box.height()<<" ";
        info<<Qt::endl;
        printf("DPR %.2f tab %lld ms total %lld ms regions %lld\n",ratio,elapsed,t.elapsed(),qint64(seen.size()));
        for(QSize expected:{QSize(192,440),QSize(560,440),QSize(500,252),QSize(416,144),QSize(490,96)})
            CHECK(std::any_of(seen.begin(),seen.end(),[&](QRect r){return r.size()==expected;}));
        hover(o,pos); // Real mouse moves may arrive while waiting for Edge.
        info<<"point "<<pos.x()<<","<<pos.y()<<" in "<<o.width()<<"x"<<o.height()<<Qt::endl;
        for(int i=0;i<10 && o.highlighted().size()!=QSize(416,144);i++){
            QTest::keyClick(&o,Qt::Key_Tab);
            info<<o.highlighted().width()<<"x"<<o.highlighted().height()<<" ";
        }
        info<<Qt::endl;
        CHECK(o.highlighted().size()==QSize(416,144));
        QTest::mouseClick(&o,Qt::LeftButton,{},pos);
        info<<"selected "<<o.selectionSize().width()<<"x"<<o.selectionSize().height()<<Qt::endl;
        CHECK(o.selectionSize()==QSize(416,144));
        o.hide();
        // Also exercise the Windows GUI executable's early dispatch and binary
        // pipe, which differ from the console test runner.
        QProcess worker;
        worker.start(QCoreApplication::applicationDirPath()+"/../Cloudscreen.exe",
                     {"--query-regions",QString::number(target.handle),QString::number(pid)});
        CHECK(worker.waitForFinished(2500) && worker.exitCode()==0);
        QDataStream stream(worker.readAllStandardOutput());
        bool found=false;
        while(!stream.atEnd()){
            QRect box;
            stream>>box;
            if(box==o.highlighted())found=true;
        }
        CHECK(found);
        info<<"Cloudscreen.exe confirmed same coordinates"<<Qt::endl;
        return 0;
    }
    return 2;
}

int main(int argc,char **argv)
{
    if(argc==4 && QByteArrayView(argv[1])=="--query-regions")
        return WindowDetector::runQuery(argv[2],argv[3]);
    QApplication app(argc,argv);
    if(app.platformName()=="windows" && argc==3 && app.arguments()[1]=="--fixture")
        return native(app.arguments()[2].toUInt());
    CHECK(app.platformName()=="offscreen");
    CHECK(!settings());
    return interaction(app.primaryScreen()->devicePixelRatio());
}
