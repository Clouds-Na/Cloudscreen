#include "app/TrayController.h"
#include "ui/EditorBar.h"
#include "ui/PinWindow.h"
#include "ui/Overlay.h"
#include <QtWidgets>
#include <QtTest/QTest>
#include <windows.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;} } while(false)

template<class T> T *visible(){
    for(auto *w:QApplication::topLevelWidgets())
        if(w->isVisible())if(auto *item=dynamic_cast<T*>(w))return item;
    return nullptr;
}
static void drag(QWidget *w,QPoint a,QPoint b,Qt::KeyboardModifiers mods={})
{
    QTest::mousePress(w,Qt::LeftButton,mods,a);
    QMouseEvent move(QEvent::MouseMove,b,w->mapToGlobal(b),Qt::NoButton,Qt::LeftButton,mods);
    QApplication::sendEvent(w,&move);
    QTest::mouseRelease(w,Qt::LeftButton,mods,b);
}
static int checkObjects(bool reedit)
{
    double d=qApp->devicePixelRatio();
    QImage f(QSize(800,600)*d,QImage::Format_RGB32);f.fill(Qt::white);
    Overlay v(f);
    v.resize(800,600);
    if(reedit)v.beginReedit(PinDocument::fromImage(f));
    v.show();qApp->processEvents();
    if(!reedit)drag(&v,{10,10},{780,580});
    auto *bar=v.findChild<EditorBar*>();CHECK(bar);
    auto button=[&](QString name){return bar->findChild<QToolButton*>(name);};
    auto key=[&](Qt::Key k,Qt::KeyboardModifiers mods={}){QTest::keyClick(&v,k,mods);};
    auto click=[&](QPoint p,Qt::KeyboardModifiers mods={}){QTest::mouseClick(&v,Qt::LeftButton,mods,p);};
    auto pt=[&](int x,int y){return QPoint(qRound(x*d),qRound(y*d));};
    auto ink=[&](int x,int y){return v.selection().pixelColor(pt(x,y)-(reedit?QPoint():pt(10,10)));};
    CHECK(button("more") && !button("more")->icon().isNull());
    auto clean=v.selection();
    button("line")->click();button("#eb414e")->click();
    drag(&v,{100,90},{300,90});
    button("#2563eb")->click();drag(&v,{180,50},{180,190});
    CHECK(ink(180,90)==QColor("#2563eb"));
    button("move")->click();click({180,120});
    button("more")->click();
    auto *menu=bar->findChild<QMenu*>();CHECK(menu && menu->isVisible());
    QAction *bottom=nullptr;
    for(auto *action:menu->actions())if(action->text().startsWith("置于底层"))bottom=action;
    CHECK(bottom && bottom->isEnabled());menu->hide();bottom->trigger();
    CHECK(ink(180,90)==QColor("#eb414e"));
    key(Qt::Key_BracketRight,Qt::ControlModifier);
    CHECK(ink(180,90)==QColor("#2563eb"));
    auto stacked=v.pinDocument();
    Editor layers;layers.restore(stacked);
    layers.history.undo();
    CHECK(layers.render(stacked.base).pixelColor(pt(180,90)-(reedit?QPoint():pt(10,10)))==QColor("#eb414e"));
    key(Qt::Key_Delete,Qt::ControlModifier|Qt::ShiftModifier);
    CHECK(v.selection()==clean);
    button("arrow")->click();drag(&v,{80,140},{180,140});
    button("move")->click();click({110,140});drag(&v,{180,140},{180,200});
    CHECK(ink(130,170)!=Qt::white && ink(130,140)==Qt::white);
    key(Qt::Key_Delete);
    button("ellipse")->click();drag(&v,{80,80},{180,180});
    button("move")->click();click({130,80});drag(&v,{180,130},{240,130});
    CHECK(ink(240,130)!=Qt::white && ink(180,130)==Qt::white);
    key(Qt::Key_Delete);
    CHECK(v.selection()==clean);
    button("rect")->click();drag(&v,{80,80},{180,120},Qt::ShiftModifier);
    CHECK(ink(120,180)!=Qt::white);
    button("line")->click();drag(&v,{300,100},{400,116},Qt::ShiftModifier);
    CHECK(ink(380,100)!=Qt::white);
    button("move")->click();drag(&v,{340,100},{340,160});
    CHECK(ink(340,100)==Qt::white && ink(340,160)!=Qt::white);
    button("#2563eb")->click();button("width7")->click();
    CHECK(ink(340,160)==QColor("#2563eb"));
    drag(&v,{400,160},{440,160});CHECK(ink(430,160)==QColor("#2563eb"));
    click({80,100},Qt::ControlModifier);
    auto before=v.selection();
    key(Qt::Key_Right);CHECK(v.selection()!=before);
    key(Qt::Key_Z,Qt::ControlModifier);CHECK(v.selection()==before);
    key(Qt::Key_D,Qt::ControlModifier);CHECK(v.selection()!=before);
    key(Qt::Key_Delete);CHECK(v.selection()==before);
    drag(&v,{40,40},{470,230},Qt::ControlModifier);
    key(Qt::Key_Delete);CHECK(v.selection()==clean);key(Qt::Key_Z,Qt::ControlModifier);
    CHECK(v.selection()==before);
    click({80,100});drag(&v,{180,180},{240,230});CHECK(ink(240,200)!=Qt::white);
    button("pen")->click();drag(&v,{100,320},{370,320});
    button("eraser")->click();drag(&v,{210,290},{210,360});
    CHECK(ink(210,320)==Qt::white);
    button("move")->click();drag(&v,{120,320},{120,370});
    CHECK(ink(210,370)==Qt::white && ink(130,370)!=Qt::white);
    key(Qt::Key_N);click({550,110});click({620,110});
    CHECK(ink(550,110)!=Qt::white);
    button("mosaic")->click();button("block0")->click();drag(&v,{490,240},{630,340});
    const auto masked=v.selection();
    CHECK(ink(540,270)==QColor("#172234"));
    key(Qt::Key_M);
    QMouseEvent move(QEvent::MouseMove,QPointF(540,270),QPointF(540,270),Qt::NoButton,{},{});
    qApp->sendEvent(&v,&move);
    QTest::keyPress(&v,Qt::Key_H);
    QImage preview(v.size(),QImage::Format_RGB32);v.render(&preview);
    CHECK(preview.pixelColor(130,370)==Qt::white);
    CHECK(preview.pixelColor(540,270)==QColor("#172234"));
    CHECK(preview.pixelColor(615,345)==QColor("#172234"));
    QTest::keyRelease(&v,Qt::Key_H);key(Qt::Key_M);
    CHECK(v.selection()==masked);
    key(Qt::Key_Delete,Qt::ControlModifier|Qt::ShiftModifier);
    CHECK(ink(130,370)==Qt::white && ink(540,270)==QColor("#172234"));
    key(Qt::Key_Z,Qt::ControlModifier);CHECK(v.selection()==masked);
    auto pin=v.pinDocument();CHECK(pin.image==masked);
    Editor copy;copy.restore(pin);CHECK(copy.render(pin.base)==masked);
    CHECK(copy.nextNumber()==3 && copy.history.canRedo());
    copy.history.redo();CHECK(copy.marks.size()==1);
    copy.history.undo();CHECK(copy.render(pin.base)==masked);
    if(reedit){
        key(Qt::Key_C);drag(&v,{50,50},{670,400});
        CHECK(v.selection()==masked.copy(QRect(pt(50,50),QSize(pt(670,400).x()-pt(50,50).x(),pt(670,400).y()-pt(50,50).y()))));
        CHECK(v.pinDocument().image==v.selection());
        key(Qt::Key_Z,Qt::ControlModifier);CHECK(v.selection()==masked);
    }
    v.reject();
    return 0;
}
static int through(bool native)
{
    QTemporaryDir dir(QDir::currentPath()+"/p1-object-XXXXXX");CHECK(dir.isValid());
    QString file=dir.filePath("settings.json"),ini=dir.filePath("mock.ini");
    {QFile f(file);CHECK(f.open(QFile::WriteOnly));f.write(R"({"version":1,"pin":{"doubleClickCopies":true}})");}
    Settings prefs(file,ini,GlobalHotkey::Backend::Isolated);
    CHECK(prefs.get().doubleClickCopies && !prefs.get().doubleClickEdits);
    SettingsWindow settings(&prefs);
    auto *choice=settings.findChild<QComboBox*>("doubleClick");
    CHECK(choice && choice->currentIndex()==1);
    choice->setCurrentIndex(2);
    Settings saved(file,ini,GlobalHotkey::Backend::Isolated);
    CHECK(saved.get().doubleClickEdits && !saved.get().doubleClickCopies);
    QImage f(800,600,QImage::Format_RGB32);f.fill(Qt::white);
    CaptureSession session([&](QScreen*){return f;},[](const QImage&){return false;});
    TrayController tray(session,&saved);
    auto *restore=tray.findChild<QSystemTrayIcon*>()->contextMenu()->findChild<QAction*>("restorePinInput");
    CHECK(restore && !restore->isVisible());
    QWidget back(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
    if(native){back.setGeometry(40,40,410,310);back.show();}
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1500));
    auto *v=visible<Overlay>();
    drag(v,{50,50},{350,260});QTest::keyClick(v,Qt::Key_T,Qt::ControlModifier);
    auto *p=visible<PinWindow>();CHECK(p);
    p->setGeometry(55,55,300,200);
    const auto bounds=p->geometry();
    auto hit=[&](QWidget *w){
        RECT r;GetWindowRect((HWND)p->winId(),&r);
        return WindowFromPoint({r.left+30,r.top+30})==(HWND)w->winId();
    };
    if(native){QTest::qWait(100);CHECK(hit(p));}
    p->setThrough(true);CHECK(restore->isVisible() && p->through());
    if(native){QTest::qWait(100);CHECK(hit(&back));}
    restore->trigger();CHECK(!p->through() && !restore->isVisible() && p->geometry()==bounds);
    if(native){QTest::qWait(100);CHECK(hit(p));}
    const auto old=p->image();
    QTest::mouseDClick(p,Qt::LeftButton,{},QPoint(42,40));
    v=visible<Overlay>();CHECK(v && session.busy());
    QTest::keyClick(v,Qt::Key_N);QTest::mouseClick(v,Qt::LeftButton,{},QPoint(110,95));
    QTest::keyClick(v,Qt::Key_C);drag(v,{45,25},{260,170});
    auto crop=v->selection();
    QTest::keyClick(v,Qt::Key_T,Qt::ControlModifier|Qt::ShiftModifier);
    PinWindow *fork=nullptr;
    for(auto *w:QApplication::topLevelWidgets())
        if(auto *other=qobject_cast<PinWindow*>(w); other && other!=p && other->isVisible())fork=other;
    CHECK(fork && fork->image()==crop && p->isVisible() && p->image()==old && !session.busy());
    QTest::mouseDClick(p,Qt::LeftButton,{},QPoint(42,40));
    v=visible<Overlay>();CHECK(v);
    QTest::keyClick(v,Qt::Key_N);QTest::mouseClick(v,Qt::LeftButton,{},QPoint(110,95));
    QTest::keyClick(v,Qt::Key_C);drag(v,{45,25},{260,170});
    QTest::keyClick(v,Qt::Key_Return);
    CHECK(!session.busy() && p->image()==crop && p->size().width()<bounds.width());
    QTest::mouseDClick(fork,Qt::LeftButton,{},QPoint(25,25));
    v=visible<Overlay>();CHECK(v);
    QTest::keyClick(v,Qt::Key_Z,Qt::ControlModifier);
    CHECK(v->selection()!=crop && p->image()==crop);
    v->reject();CHECK(fork->image()==crop);
    return 0;
}
int main(int argc,char **argv){
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    bool native=app.arguments().contains("--desktop-check")&&app.platformName()=="windows";
    CHECK(native||app.platformName()=="offscreen");
    if(!native){CHECK(!checkObjects(false));CHECK(!checkObjects(true));}
    CHECK(!through(native));
    puts("PASS P1 object tools and pins");
}
