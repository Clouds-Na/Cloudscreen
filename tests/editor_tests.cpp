#include "app/CaptureSession.h"
#include "ui/EditorBar.h"
#include "ui/Overlay.h"
#include <QApplication>
#include <QClipboard>
#include <QScreen>
#include <QtTest/QTest>
#include <cstdio>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"Failed line %d: %s\n",__LINE__,#x);return 1;} }while(false)

static Overlay *view()
{
    for (auto *w: QApplication::topLevelWidgets())
        if (w->isVisible() && dynamic_cast<Overlay*>(w)) return static_cast<Overlay*>(w);
    return nullptr;
}

static void drag(Overlay *w,QPoint a,QPoint b)
{
    QTest::mousePress(w,Qt::LeftButton,{},a);
    QTest::mouseMove(w,b);
    QTest::mouseRelease(w,Qt::LeftButton,{},b);
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const bool nativePreview=app.arguments().contains("--preview") && app.platformName()=="windows";
    CHECK(nativePreview || app.platformName()=="offscreen");
    app.setQuitOnLastWindowClosed(false);
    auto *clip=app.clipboard();
    if (!nativePreview) clip->setText("keep");
    const auto size=app.primaryScreen()->size();
    QImage original(size*2,QImage::Format_RGB32);
    original.fill(QColor("#f7faff"));
    QPainter p(&original);
    p.setPen(QColor("#1b3253"));
    QFont font("Consolas");
    font.setPixelSize(24);
    p.setFont(font);
    p.drawText(180,200,"C_Screen  /  editor");
    p.drawText(180,270,"main.cpp    line 12");
    p.end();

    bool fail=true;
    int writes=0,grabs=0;
    CaptureSession session([&](QScreen*){++grabs;return original;},
        [&](const QImage &img){++writes;return !nativePreview && !fail && Desktop::copy(img);});
    auto start=[&](bool quick=false){
        session.start(0,quick);
        return QTest::qWaitFor([]{return view()!=nullptr;},1500);
    };
    CHECK(start());
    auto *w=view();
    drag(w,{60,60},{340,240});
    auto *bar=w->findChild<EditorBar*>();
    CHECK(bar && bar->isVisible() && w->rect().contains(bar->geometry()));
    CHECK(writes==0 && (nativePreview || clip->text()=="keep") && w->selection()==original.copy(120,120,560,360));
    if (!nativePreview) {
        int oldY=bar->y();
        QTest::keyClick(w,Qt::Key_Tab);
        CHECK(bar->y()!=oldY);
        QTest::keyClick(w,Qt::Key_Tab);
        CHECK(bar->y()==oldY);
    }
    auto button=[&](QString name){return bar->findChild<QToolButton*>(name);};
    auto click=[&](QString name){QTest::mouseClick(button(name),Qt::LeftButton);};
    auto ctrl=[&](Qt::Key k){QTest::keyClick(w,k,Qt::ControlModifier);};
    for(auto id:{"move","rect","ellipse","line","arrow","undo","redo","cancel","copy"}) {
        auto *b=button(id);
        CHECK(b && !b->icon().isNull() && !b->toolTip().isEmpty());
        CHECK(bar->rect().contains(b->geometry()));
    }
    CHECK(!button("undo")->isEnabled() && !button("redo")->isEnabled());
    for(int j=-1;j<=1;++j) for(int i=-1;i<=1;++i) {
        if(!i && !j) continue;
        QPoint a(200+140*i,150+90*j);
        drag(w,a,a+QPoint(5*i,5*j));
        CHECK(w->selectionSize()==QSize(560+10*qAbs(i),360+10*qAbs(j)));
        ctrl(Qt::Key_Z);
        CHECK(w->selectionSize()==QSize(560,360));
    }
    for(auto type:{"rect","ellipse","line","arrow"}){
        click(type);
        CHECK(button(type)->isChecked());
        CHECK(w->rect().contains(bar->geometry()));
        auto prev=w->selection();
        if (button("arrow")->isChecked()) {click("#2563eb");click("width7");}
        drag(w,{100,100},{290,190});
        CHECK(w->selection()!=prev);
        click("undo");
        CHECK(w->selection()==prev);
        click("redo");
        ctrl(Qt::Key_Z);
    }
    click("rect");
    drag(w,{82,117},{222,144});
    click("arrow");
    drag(w,{290,90},{230,130});
    auto marked=w->selection();
    CHECK(marked.pixelColor(340,140)==QColor("#2563eb"));
    if(app.arguments().contains("--preview")) {
        app.processEvents();
        CHECK(w->grab(QRect(0,0,420,350)).save("editor-preview.png"));
        if (nativePreview) {
            click("copy");
            CHECK(writes==1 && view()==w);
            QTest::keyClick(w,Qt::Key_Escape);
            CHECK(!view() && !session.busy());
            return 0;
        }
    }
    click("move");
    drag(w,{110,120},{120,130});
    CHECK(w->selection().pixelColor(320,120)==QColor("#2563eb"));
    QTest::keyClick(w,Qt::Key_Right);
    CHECK(w->selection().pixelColor(319,120)==QColor("#2563eb"));
    ctrl(Qt::Key_Z);
    ctrl(Qt::Key_Z);
    CHECK(w->selection()==marked);
    ctrl(Qt::Key_Y);
    ctrl(Qt::Key_Z);
    QTest::mousePress(w,Qt::LeftButton,{},QPoint(90,90));
    QTest::mouseMove(w,{140,140});
    QTest::keyClick(w,Qt::Key_Escape);
    QTest::mouseRelease(w,Qt::LeftButton,{},QPoint(140,140));
    CHECK(w->selection()==marked && bar->isVisible());
    click("line");
    drag(w,{80,210},{200,210});
    CHECK(!button("redo")->isEnabled());
    auto final=w->selection();
    ctrl(Qt::Key_C);
    CHECK(writes==1 && view()==w && bar->isVisible() && w->selection()==final);
    CHECK(clip->text()=="keep");
    fail=false;
    click("copy");
    CHECK(!view() && !session.busy() && clip->image()==final && grabs==1);
    CHECK(start());
    drag(view(),{1,1},view()->rect().bottomRight());
    CHECK(view()->rect().contains(view()->findChild<EditorBar*>()->geometry()));
    QTest::mouseClick(view()->findChild<QToolButton*>("cancel"),Qt::LeftButton);
    CHECK(!view() && clip->image()==final && writes==2);
    CHECK(start(true));
    drag(view(),{30,30},{90,90});
    CHECK(!view() && clip->image()==original.copy(60,60,120,120) && writes==3);
    return 0;
}
