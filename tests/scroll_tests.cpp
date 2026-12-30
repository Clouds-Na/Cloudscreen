#include "app/CaptureSession.h"
#include "core/ScrollStitch.h"
#include "core/Selection.h"
#include "ui/ScrollPanel.h"
#include "ui/SplitDialog.h"
#include "ui/Overlay.h"
#include "ui/PinWindow.h"
#include "ui/EditorBar.h"
#include <QtWidgets>
#include <QtTest/QTest>
#include <atomic>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)

template<class T> T *visible()
{
    for(auto *w:QApplication::topLevelWidgets())
        if(w->isVisible())if(auto *v=qobject_cast<T*>(w))return v;
    return nullptr;
}

static QImage pattern(int width,int height)
{
    QImage img(width,height,QImage::Format_RGB32);
    for(int y=0;y<height;++y){
        auto line=reinterpret_cast<QRgb*>(img.scanLine(y));
        for(int x=0;x<width;++x)
            line[x]=qRgb((y>>8)&255,y&255,(x+y)%211);
    }
    return img;
}

static int stitch()
{
    using S=ScrollStitch;
    auto doc=pattern(320,4000);
    auto page=[&](int y){return doc.copy(0,y,320,500);};
    S s;
    CHECK(s.append({})==S::Failed);
    CHECK(s.append(page(0))==S::Added);
    CHECK(s.append(page(0))==S::Unchanged);
    CHECK(!s.undo());
    int offset=0;
    for(int step:{1,22,70,315,10,350,200,125,43,300}){
        offset+=step;
        CHECK(s.append(page(offset))==S::Added);
        CHECK(s.render()==doc.copy(0,0,320,500+offset));
    }
    CHECK(s.undo() && s.undo());
    offset-=343;
    CHECK(s.append(page(offset))==S::Unchanged);
    CHECK(s.append(page(offset+485))==S::Mismatch);
    CHECK(s.append(page(offset-50))==S::Revisited);
    CHECK(s.append(page(offset))==S::Revisited);
    auto dynamic=page(offset+50);
    dynamic.setPixel(11,2,qRgb(0,0,0));
    CHECK(s.append(dynamic)==S::Mismatch);
    CHECK(s.render()==doc.copy(0,0,320,500+offset));
    S both;
    int lo=1600,hi=1600;
    CHECK(both.append(page(lo))==S::Added);
    for(int y:{1250,1000,1150,1441,1803,1988,1777,1400,1111,921,770,887,1300,1700,1900,2123}){
        bool grows=y<lo || y>hi;
        CHECK(both.append(page(y))==(grows?S::Added:S::Revisited));
        lo=qMin(lo,y);hi=qMax(hi,y);
        auto expected=doc.copy(0,lo,320,hi-lo+500);
        CHECK(both.render()==expected);
        CHECK(both.preview(expected.size())==expected);
    }
    CHECK(both.append(page(2012))==S::Revisited);
    CHECK(both.undo() && both.render()==doc.copy(0,770,320,1988-770+500));
    CHECK(both.undo() && both.render()==doc.copy(0,921,320,1988-921+500));
    CHECK(both.append(page(801))==S::Added);
    CHECK(both.render()==doc.copy(0,801,320,1988-801+500));
    CHECK(both.append(page(1900))==S::Revisited);
    CHECK(both.append(page(1120))==S::Revisited);
    CHECK(both.append(page(2060))==S::Added);
    CHECK(both.append(page(630))==S::Added);
    CHECK(both.append(page(2750))==S::Mismatch);
    CHECK(both.render()==doc.copy(0,630,320,2060-630+500));
    CHECK(both.undo() && both.undo());
    CHECK(both.render()==doc.copy(0,801,320,1988-801+500));
    auto repeat=doc;
    for(int y=20;y<repeat.height();++y)
        memcpy(repeat.scanLine(y),repeat.constScanLine(y%20),repeat.bytesPerLine());
    S periodic;
    CHECK(periodic.append(repeat.copy(0,0,320,500))==S::Added);
    CHECK(periodic.append(repeat.copy(0,17,320,500))==S::Mismatch);
    S limit;
    CHECK(limit.append(doc.copy(0,0,320,100))==S::Added);
    for(int i=1;i<1000;++i)CHECK(limit.append(doc.copy(0,i,320,100))==S::Added);
    CHECK(limit.append(doc.copy(0,1000,320,100))==S::Limit);
    CHECK(limit.size().height()==1099);
    CHECK(limit.append(doc.copy(0,900,320,100))==S::Revisited);
    CHECK(limit.append(doc.copy(0,0,320,100))==S::Revisited);
    CHECK(limit.undo() && limit.size().height()==1098);
    return 0;
}

class Fixture:public QWidget{
public:
    QImage image;
    void paintEvent(QPaintEvent*)override{QPainter p(this);p.drawImage(rect(),image);}
};

static int horizontal()
{
    auto work=qApp->primaryScreen()->availableGeometry();
    auto area=work.adjusted(10,42,-10,-110);
    auto doc=pattern(820,1000);
    int offset=0,outputs=0,grabs=0;
    ScrollPanel panel([&]{++grabs;return doc.copy(0,offset,820,430);});
    CHECK(!panel.begin(work));
    QObject::connect(&panel,&ScrollPanel::output,[&](QImage,ScrollPanel::Action){++outputs;});
    CHECK(panel.begin(area));
    qApp->processEvents();
    for(auto *button:panel.findChildren<QPushButton*>()){
        QRect actual(button->mapTo(&panel,QPoint()),button->size());
        CHECK(panel.rect().contains(actual) && !area.intersects(actual));
        CHECK(!button->icon().isNull());
        for(auto *other:panel.findChildren<QPushButton*>())
            CHECK(button==other || !button->geometry().intersects(other->geometry()));
    }
    offset=480; // no common pixels (the old 390 px jump now aligns)
    auto hint=panel.findChild<QLabel*>("scrollHint");
    CHECK(QTest::qWaitFor([&]{return hint->text().contains("未拼接");},1500));
    panel.findChild<QPushButton*>("copyLong")->click();
    CHECK(!outputs && hint->text().contains("末屏"));
    panel.findChild<QPushButton*>("pauseLong")->click();
    panel.findChild<QPushButton*>("cancelLong")->click();
    CHECK(!panel.isVisible());
    int before=grabs;
    QTest::qWait(280);
    CHECK(grabs==before && !outputs);
    return 0;
}

// Exercise the production worker pair even in offscreen CTest. Blocking
// the first capture until the event loop runs proves submit doesn't join it.
static int threaded()
{
    auto doc=pattern(620,2800);
    auto frame=[&](int y){return doc.copy(0,y,620,420);};
    const auto area=qApp->primaryScreen()->availableGeometry().adjusted(15,40,-200,-90);
    for(int run=0;run<10;++run){
        QSemaphore entered,release;
        std::atomic_int calls=0;
        std::atomic_bool timeout=false;
        int outputs=0,closed=0;
        QImage result;
        ScrollPanel panel([&]{return frame(0);});
        panel.useThreadedCapture({620,420},[&]{
            if(++calls==1){
                entered.release();
                if(!release.tryAcquire(1,1500))timeout=true;
                return frame(220);
            }
            return frame(470);
        });
        QObject::connect(&panel,&ScrollPanel::output,[&](QImage im,ScrollPanel::Action action){
            ++outputs;
            if(action==ScrollPanel::Pin)result=im;
        });
        QObject::connect(&panel,&QDialog::finished,[&]{++closed;});
        CHECK(panel.begin(area));
        CHECK(entered.tryAcquire(1,1500));
        auto click=[&](const char *id){panel.findChild<QPushButton*>(id)->click();};
        QTimer::singleShot(0,&panel,[&]{release.release();});
        click("pinLong");
        click("copyLong");
        CHECK(!outputs && !timeout);
        if(run%2){
            click("cancelLong");
            CHECK(!panel.isVisible());
            CHECK(QTest::qWaitFor([&]{return closed==1;},2000));
            CHECK(!outputs && !timeout);
        }else{
            CHECK(QTest::qWaitFor([&]{return outputs==1;},2000));
            CHECK(!timeout && calls==2 && result==doc.copy(0,0,620,890));
            panel.accept();
        }
    }

    std::atomic_int offset=0,grabs=0;
    ScrollPanel panel([&]{return frame(0);});
    panel.useThreadedCapture({620,420},[&]{
        ++grabs;
        int y=offset.load();
        return y<0?QImage{}:frame(y);
    });
    auto button=[&](const char *id){return panel.findChild<QPushButton*>(id);};
    auto pause=button("pauseLong"),undo=button("undoLong");
    auto hint=panel.findChild<QLabel*>("scrollHint");
    QList<ScrollPanel::Action> outputs;
    QImage result;
    QObject::connect(&panel,&ScrollPanel::output,[&](QImage im,ScrollPanel::Action action){
        result=im;outputs.append(action);
        panel.resume({});
    });
    CHECK(panel.begin(area));
    auto thumb=panel.findChild<QLabel*>("thumbnail");
    const auto firstKey=thumb->pixmap().cacheKey();
    offset=100;
    CHECK(QTest::qWaitFor([&]{return undo->isEnabled() && thumb->pixmap().cacheKey()!=firstKey;},1500));
    pause->click();
    CHECK(QTest::qWaitFor([&]{return pause->isEnabled() && pause->toolTip()=="继续";},1500));
    int before=grabs;
    offset=1500;
    button("saveLong")->click();
    CHECK(QTest::qWaitFor([&]{return outputs.size()==1;},1500));
    CHECK(outputs.last()==ScrollPanel::Save && result==doc.copy(0,0,620,520) && grabs==before);
    undo->click();
    CHECK(QTest::qWaitFor([&]{return pause->isEnabled() && !undo->isEnabled();},1500));
    button("editLong")->click();
    CHECK(QTest::qWaitFor([&]{return outputs.size()==2;},1500));
    CHECK(outputs.last()==ScrollPanel::Edit && result==frame(0));
    pause->click();
    CHECK(QTest::qWaitFor([&]{return hint->text().contains("未拼接");},1500));
    button("copyLong")->click();
    CHECK(QTest::qWaitFor([&]{return hint->text().contains("末屏");},1500));
    CHECK(outputs.size()==2);
    button("copyLong")->click();
    CHECK(QTest::qWaitFor([&]{return outputs.size()==3;},1500));
    CHECK(outputs.last()==ScrollPanel::Copy && result==frame(0));
    offset=110;
    pause->click();
    CHECK(QTest::qWaitFor([&]{return undo->isEnabled();},1500));
    undo->click();
    CHECK(QTest::qWaitFor([&]{return pause->isEnabled() && !undo->isEnabled();},1500));
    offset=-1;
    pause->click();
    CHECK(QTest::qWaitFor([&]{return pause->isEnabled() && pause->toolTip()=="继续";},1500));
    offset=150;
    pause->click();
    CHECK(QTest::qWaitFor([&]{return undo->isEnabled();},1500));
    bool closed=false;
    QObject::connect(&panel,&QDialog::finished,[&]{closed=true;});
    button("cancelLong")->click();
    CHECK(!panel.isVisible());
    CHECK(QTest::qWaitFor([&]{return closed;},1500));
    CHECK(outputs.size()==3);
    return 0;
}

static int flow(bool native)
{
    auto *screen=qApp->primaryScreen();
    const auto size=screen->size()*screen->devicePixelRatio();
    auto doc=pattern(size.width(),size.height()+400);
    Fixture fixture;
    auto jump=[&](int y){
        fixture.image=doc.copy(0,y,size.width(),size.height());
        if(native){fixture.repaint();Desktop::syncHiddenWindows();}
    };
    jump(0);
    if(native){
        fixture.setWindowFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
        fixture.showFullScreen();
        CHECK(QTest::qWaitForWindowExposed(&fixture));
        QTest::qWait(200);
    }
    bool fail=true;
    QImage output;
    std::function<QImage(QScreen*)> grab=Desktop::capture;
    if(!native)grab=[&](QScreen*){return fixture.image;};
    CaptureSession session(grab,[&](const QImage &im){
        if(fail)return false;
        output=im;return true;
    });
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1500));
    auto *view=visible<Overlay>();
    QPoint a(12,28),b(158,255);
    auto selected=pixelBounds(a,b,view->size(),size);
    QTest::mousePress(view,Qt::LeftButton,{},a);
    QTest::mouseRelease(view,Qt::LeftButton,{},b);
    auto button=view->findChild<QToolButton*>("scroll");
    CHECK(button);
    button->click();
    auto *panel=visible<ScrollPanel>();
    CHECK(panel && session.busy() && !visible<Overlay>());
    auto control=[&](const char *name){return panel->findChild<QPushButton*>(name);};
    auto undo=control("undoLong");
    CHECK(!undo->isEnabled());
    for(auto *item:panel->findChildren<QPushButton*>())
        CHECK(panel->rect().contains(item->geometry()));
    QTest::qWait(300);
    jump(80);
    CHECK(QTest::qWaitFor([&]{return undo->isEnabled();},1500));
    if(native){
        QTest::qWait(180);
        panel->grab().save("scroll-panel.png");
        CHECK(panel->mask().contains({4,4}));
        CHECK(!panel->mask().contains({60,90}));
    }
    undo->click();
    CHECK(QTest::qWaitFor([&]{return control("pauseLong")->isEnabled() && !undo->isEnabled();},1500));
    control("pauseLong")->click();
    CHECK(QTest::qWaitFor([&]{return undo->isEnabled();},1500));
    control("copyLong")->click();
    CHECK(QTest::qWaitFor([&]{return panel->isEnabled() && control("copyLong")->isEnabled();},1500));
    CHECK(session.busy() && output.isNull());
    fail=false;
    control("copyLong")->click();
    CHECK(QTest::qWaitFor([&]{return !session.busy();},1500));
    CHECK(output==doc.copy(selected.adjusted(0,0,0,80)));
    if(native)return 0;
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1500));
    view=visible<Overlay>();
    QTest::mousePress(view,Qt::LeftButton,{},a);
    QTest::mouseRelease(view,Qt::LeftButton,{},b);
    QTest::keyClick(view,Qt::Key_L);
    panel=visible<ScrollPanel>();
    CHECK(panel);
    jump(160);
    CHECK(QTest::qWaitFor([&]{return control("undoLong")->isEnabled();},1500));
    control("saveLong")->click();
    auto dialog=visible<QFileDialog>();
    CHECK(dialog);
    dialog->reject();
    CHECK(session.busy() && panel->isEnabled());
    control("saveLong")->click();
    dialog=visible<QFileDialog>();
    QTemporaryDir dir;
    CHECK(dir.isValid() && dialog);
    QString path=dir.filePath("sample.png");
    dialog->selectFile(path);
    static_cast<QDialog*>(dialog)->accept();
    CHECK(QTest::qWaitFor([&]{return !session.busy();},2000));
    CHECK(QImage(path).convertToFormat(QImage::Format_RGB32)==doc.copy(selected.translated(0,80).adjusted(0,0,0,80)));
    return 0;
}

static int varied()
{
    using S=ScrollStitch;
    QImage doc(720,8400,QImage::Format_RGB32);doc.fill(Qt::white);
    QRandomGenerator rnd(122);
    QPainter p(&doc);
    for(int y=0;y<doc.height();y+=28){
        for(int x=32;x<598;x+=9)p.fillRect(x,y,5+rnd.bounded(4),5+rnd.bounded(15),QColor("#18345e"));
    }
    p.end();
    auto capture=[&](int y){
        auto viewport=doc.copy(0,y,720,700);
        QPainter a(&viewport);
        a.fillRect(0,0,720,36,QColor("#efefef"));
        a.fillRect(0,650,720,50,QColor("#eeeeee"));
        a.fillRect(300,600,40,33,Qt::red);
        a.fillRect(665,201,28,60,QColor(y%256,170,28));
        a.end();
        return viewport;
    };
    S s;
    CHECK(s.append(capture(0))==S::Added);
    for(int i=1;i<=22;i++){
        auto tile=capture(i*265);
        if(i==6 || i==14){
            tile.fill(Qt::white);
            CHECK(s.append(tile)==S::Mismatch);
        }else CHECK(s.append(tile)==S::Added);
    }
    CHECK(s.size()==QSize(720,6530));
    // Simulate fractional scrolling after a browser compositor redraw.
    for(int shift:{35,133,302,411}){
        S fractional;
        CHECK(fractional.append(capture(0))==S::Added);
        auto f=capture(shift);
        for(int y=0;y<f.height()-1;++y){
            auto *row=reinterpret_cast<QRgb*>(f.scanLine(y));
            auto *next=reinterpret_cast<const QRgb*>(f.constScanLine(y+1));
            for(int x=0;x<f.width();++x)
                row[x]=qRgb((3*qRed(row[x])+qRed(next[x]))/4,
                            (3*qGreen(row[x])+qGreen(next[x]))/4,
                            (3*qBlue(row[x])+qBlue(next[x]))/4);
        }
        auto result=fractional.append(f);
        if(result!=S::Added)fprintf(stderr,"fractional shift %d result %d\n",shift,result);
        CHECK(result==S::Added);
        CHECK(fractional.size().height()==700+shift);
    }
    CHECK(s.render().copy(0,36,650,6360)==doc.copy(0,36,650,6360));
    S reverse;
    CHECK(reverse.append(capture(22*265))==S::Added);
    for(int i=21;i>=0;--i)
        if(i!=6 && i!=14)CHECK(reverse.append(capture(i*265))==S::Added);
    CHECK(reverse.render().copy(0,36,650,6360)==doc.copy(0,36,650,6360));
    return 0;
}

static int longFlow(bool native)
{
    auto screen=qApp->primaryScreen();
    auto size=screen->size()*screen->devicePixelRatio();
    auto doc=pattern(size.width(),size.height()+3200);
    int offset=0;
    QImage copied;
    CaptureSession session([&](QScreen*){return doc.copy(0,offset,size.width(),size.height());},
                           [&](const QImage &im){copied=im;return true;});
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1000));
    auto view=visible<Overlay>();
    QPoint a(22,52),b(screen->size().width()*3/5,screen->size().height()-90);
    auto selected=pixelBounds(a,b,view->size(),size);
    QTest::mousePress(view,Qt::LeftButton,{},a);
    QTest::mouseRelease(view,Qt::LeftButton,{},b);
    QTest::keyClick(view,Qt::Key_L);
    auto panel=visible<ScrollPanel>();
    CHECK(panel);
    auto tool=[&](const char *name){return panel->findChild<QPushButton*>(name);};
    for(int i=0;i<16;++i){
        offset+=160;
        QTest::qWait(64);
    }
    QTest::qWait(150);
    CHECK(tool("undoLong")->isEnabled());
    if(native)panel->grab().save("wide-panel.png");
    CHECK(!panel->findChild<QScrollBar*>());
    auto thumb=panel->findChild<QLabel*>("thumbnail");
    CHECK(thumb);
    if(thumb->isVisible()){
        auto px=thumb->pixmap().size();
        CHECK(px.height()<=size.height());
        CHECK(qAbs(px.width()-px.height()*double(selected.width())/(selected.height()+offset))<2);
    }
    tool("editLong")->click();
    auto host=[]()->QWidget*{
        for(auto w:qApp->topLevelWidgets())if(w->objectName()=="longEditor" && w->isVisible())return w;
        return nullptr;
    };
    CHECK(host());
    auto canvas=host()->findChild<Overlay*>();
    CHECK(canvas && canvas->selection()==doc.copy(selected.adjusted(0,0,0,offset)));
    QTest::keyClick(canvas,Qt::Key_Escape);
    CHECK(!host() && panel->isVisible() && session.busy());
    tool("editLong")->click();
    CHECK(host());
    canvas=host()->findChild<Overlay*>();
    auto bar=host()->findChild<EditorBar*>();
    auto scroll=host()->findChild<QScrollArea*>("longCanvas");
    CHECK(canvas && bar && scroll && bar->docked);
    CHECK(!host()->windowIcon().isNull());
    auto before=canvas->selection();
    auto origin=bar->mapToGlobal(QPoint());
    auto draw=[&](Tool t,int y){
        bar->select(t);
        QTest::mousePress(canvas,Qt::LeftButton,{},QPoint(25,y));
        QTest::mouseRelease(canvas,Qt::LeftButton,{},QPoint(142,y+35));
    };
    draw(Tool::Line,42);
    auto first=canvas->selection();
    CHECK(first!=before);
    auto dragToEnd=[](QScrollArea *area){
        auto slider=area->verticalScrollBar();
        if(!QTest::qWaitFor([&]{return slider->isVisible() && slider->maximum()>0;},1000))return false;
        const QPoint start(slider->width()/2,10), end(start.x(),slider->height()-1);
        QTest::mousePress(slider,Qt::LeftButton,{},start);
        QTest::mouseMove(slider,end);
        QTest::mouseRelease(slider,Qt::LeftButton,{},end);
        return slider->value()==slider->maximum() && area->widget()->y()<0;
    };
    CHECK(dragToEnd(scroll));
    draw(Tool::Mosaic,canvas->height()-80);
    CHECK(bar->mapToGlobal(QPoint())==origin);
    auto second=canvas->selection();
    CHECK(second!=first);
    auto splitCheck=[&]{
        int position=scroll->verticalScrollBar()->value();
        bar->findChild<QToolButton*>("split")->click();
        auto dialog=visible<SplitDialog>();
        if(!dialog || host() || !session.busy())return false;
        dialog->findChild<QToolButton*>("six")->click();
        dialog->findChild<QListWidget*>("pieces")->setCurrentRow(5);
        dialog->findChild<QToolButton*>("copyTile")->click();
        dialog->reject();
        int y=second.height()*5/6;
        return host() && bar->isVisible() && bar->isEnabled() && canvas->selection()==second &&
               copied==second.copy(0,y,second.width(),second.height()-y) &&
               scroll->verticalScrollBar()->value()==position;
    };
    CHECK(splitCheck());
    if(native)host()->grab().scaledToWidth(760,Qt::SmoothTransformation).save("long-editor.png");
    bar->findChild<QToolButton*>("pin")->click();
    auto pin=visible<PinWindow>();
    CHECK(pin && !session.busy() && pin->image()==second && pin->isLongForm());
    QPoint pt(80,80);
    auto wheel=[&](Qt::KeyboardModifiers mods){
        QWheelEvent event(pt,pin->mapToGlobal(pt),{},QPoint(0,-120),Qt::NoButton,mods,Qt::NoScrollPhase,false);
        QApplication::sendEvent(pin,&event);
    };
    CHECK(screen->availableGeometry().size().height()>=pin->height());
    auto displayed=pin->grab().toImage().convertToFormat(QImage::Format_RGB32);
    auto expected=second.scaled(displayed.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    for(int y=6;y<displayed.height()-6;y+=13){
        auto actual=displayed.pixelColor(displayed.width()/2,y);
        auto wanted=expected.pixelColor(displayed.width()/2,y);
        if(qAbs(actual.blue()-wanted.blue())>=8 || qAbs(actual.red()-wanted.red())>=8)
            fprintf(stderr,"pin row %d expected %d/%d actual %d/%d size %d x %d dpr %.2f\n",
                    y,wanted.blue(),wanted.red(),actual.blue(),actual.red(),displayed.width(),displayed.height(),pin->devicePixelRatioF());
        CHECK(qAbs(actual.blue()-wanted.blue())<8 && qAbs(actual.red()-wanted.red())<8);
    }
    auto w=pin->width();
    wheel(Qt::NoModifier);
    CHECK(pin->width()<w);
    wheel(Qt::ControlModifier);
    CHECK(pin->width()<w);
    QTest::keyClick(pin,Qt::Key_E,Qt::ControlModifier);
    CHECK(host() && !pin->isVisible());
    canvas=host()->findChild<Overlay*>();
    bar=host()->findChild<EditorBar*>();
    CHECK(canvas && bar && canvas->selection()==second);
    scroll=host()->findChild<QScrollArea*>("longCanvas");
    CHECK(!host()->windowIcon().isNull() && scroll && dragToEnd(scroll));
    CHECK(canvas->selection()==second);
    CHECK(splitCheck());
    QTest::keyClick(canvas,Qt::Key_Z,Qt::ControlModifier);
    CHECK(canvas->selection()==first);
    QTest::keyClick(canvas,Qt::Key_Y,Qt::ControlModifier);
    draw(Tool::Arrow,canvas->height()-150);
    auto third=canvas->selection();
    CHECK(third!=second);
    QTest::keyClick(canvas,Qt::Key_Return);
    CHECK(!session.busy() && pin->isVisible() && pin->image()==third);
    QTest::keyClick(pin,Qt::Key_C,Qt::ControlModifier);
    CHECK(copied==third);
    pin->hide();
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1000));
    view=visible<Overlay>();
    QTest::mousePress(view,Qt::LeftButton,{},a);
    QTest::mouseRelease(view,Qt::LeftButton,{},b);
    QTest::keyClick(view,Qt::Key_L);
    panel=visible<ScrollPanel>();
    CHECK(panel);
    offset+=90;
    tool("pinLong")->click();
    auto direct=visible<PinWindow>();
    CHECK(!session.busy() && direct && direct->isLongForm());
    CHECK(direct->image()==doc.copy(selected.translated(0,offset-90).adjusted(0,0,0,90)));
    return 0;
}

int main(int argc,char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    if(app.arguments().contains("--reader-check"))return threaded();
    bool native=app.platformName()=="windows" && app.arguments().contains("--desktop-check");
    CHECK(native || app.platformName()=="offscreen");
    CHECK(stitch()==0);
    if(!native)CHECK(horizontal()==0);
    CHECK(varied()==0);
    CHECK(flow(native)==0);
    CHECK(longFlow(native)==0);
    if(native){
        QFile record("native-verified.txt");
        CHECK(record.open(QIODevice::WriteOnly));
        record.write("PASS native scroll, pin pixels, no preview scrollbar, edit and re-edit");
    }
    puts("PASS scroll");
}
