#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include <QApplication>
#include <QClipboard>
#include <QPlainTextEdit>
#include <QInputMethodEvent>
#include <QtTest/QTest>
#include <cstdio>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"Failed line %d: %s\n",__LINE__,#x);return 1;} }while(false)

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const bool native=app.arguments().contains("--preview") && app.platformName()=="windows";
    CHECK(native || app.platformName()=="offscreen");
    const QSize logical=native ? QSize(740,500) : QSize(400,480);
    const qreal scale=app.devicePixelRatio();
    QImage src(logical*scale,QImage::Format_RGB32);
    src.fill(QColor("#f4f8fe"));
    QPainter p(&src);
    p.scale(scale,scale);
    QFont f("Microsoft YaHei UI");
    f.setPixelSize(18);
    p.setFont(f);
    p.setPen(QColor("#172842"));
    p.drawText(50,80,"C_Screen    /    v0.5.0");
    for(int i=0;i<40;i++)p.fillRect(52+i*4,110,3,20+i%4*3,QColor("#335084"));
    p.end();
    Overlay w(src);
    w.resize(logical);
    w.show();
    CHECK(QTest::qWaitForWindowExposed(&w));
    int writes=0;
    QImage result;
    QObject::connect(&w,&Overlay::copyRequested,[&]{
        ++writes;
        result=w.selection();
    });
    auto drag=[&](QPoint a,QPoint b){
        QTest::mousePress(&w,Qt::LeftButton,{},a);
        QTest::mouseMove(&w,b);
        QTest::mouseRelease(&w,Qt::LeftButton,{},b);
    };
    drag({20,20},{native?710:380,310});
    auto *bar=w.findChild<EditorBar*>();
    CHECK(bar);
    auto button=[&](QString id){return bar->findChild<QToolButton*>(id);};
    auto click=[&](QString id){QTest::mouseClick(button(id),Qt::LeftButton);};
    auto field=[&]() -> QPlainTextEdit* {
        for(auto *item:w.findChildren<QPlainTextEdit*>())if(item->isVisible())return item;
        return nullptr;
    };
    auto at=[&](int x,int y){return QPoint(qRound((x-20)*scale),qRound((y-20)*scale));};
    for(auto id:{"mosaic","text","pen","eraser"}){
        auto *b=button(id);
        CHECK(b && b->isVisible() && !b->icon().isNull());
        click(id);
        CHECK(w.rect().contains(bar->geometry()));
        for(auto *child:bar->findChildren<QToolButton*>()){
            if(child->isVisible())CHECK(bar->rect().contains(QRect(child->mapTo(bar,QPoint()),child->size())));
        }
    }
    const auto clean=w.selection();
    click("pen");
    click("width7");
    QTest::mouseClick(&w,Qt::LeftButton,{},QPoint(250,160));
    CHECK(w.selection().pixel(at(250,160))!=clean.pixel(at(250,160)));
    click("undo");
    CHECK(w.selection()==clean);
    drag({50,160},{280,160});
    const auto ink=w.selection();
    CHECK(ink.pixel(at(150,160))!=clean.pixel(at(150,160)));
    click("eraser");
    click("erase24");
    drag({150,140},{150,200});
    auto erased=w.selection();
    CHECK(erased.pixel(at(150,160))==clean.pixel(at(150,160)));
    CHECK(erased.pixel(at(100,160))==ink.pixel(at(100,160)));
    click("undo");CHECK(w.selection()==ink);
    click("redo");CHECK(w.selection()==erased);
    click("mosaic");
    click("block16");
    drag({140,145},{45,100});
    auto mosaic=w.selection();
    CHECK(mosaic!=erased);
    CHECK(mosaic.pixel(at(60,120))==mosaic.pixel(at(61,120)));
    CHECK(mosaic.pixel(at(150,120))==clean.pixel(at(150,120)));
    click("block0");
    drag({155,105},{215,145});
    click("eraser");
    drag({170,90},{170,155});
    click("pen");
    drag({110,125},{270,125});
    auto masked=w.selection();
    CHECK(masked.pixelColor(at(170,125))==QColor("#172234"));
    CHECK(masked.pixelColor(at(90,115))==mosaic.pixelColor(at(90,115)));
    click("mosaic");
    click("block8");
    drag({140,95},{220,150});
    const auto overlap=w.selection();
    for(int y=106;y<145;++y)
        for(int x=156;x<215;++x)
            CHECK(overlap.pixelColor(at(x,y))==QColor("#172234"));
    click("undo");
    CHECK(w.selection()==masked);
    click("move");
    QTest::keyClick(&w,Qt::Key_Right);
    CHECK(w.selection().copy(0,0,masked.width()-1,masked.height())==
          masked.copy(1,0,masked.width()-1,masked.height()));
    click("undo");
    CHECK(w.selection()==masked);
    click("pen");
    QTest::mousePress(&w,Qt::LeftButton,{},QPoint(40,180));
    for(int i=0;i<1000;i++){
        QPointF pt(40+i%270,180+(i%11));
        QMouseEvent move(QEvent::MouseMove,pt,pt,Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(&w,&move);
        if (i%100==0) app.processEvents();
    }
    QTest::mouseRelease(&w,Qt::LeftButton,{},QPoint(300,180));
    CHECK(w.selection()!=masked);
    click("undo");
    CHECK(w.selection()==masked);
    click("text");
    QTest::mouseClick(&w,Qt::LeftButton,{},QPoint(50,205));
    CHECK(field());
    QInputMethodEvent pre("zhong",{});
    QApplication::sendEvent(field(),&pre);
    CHECK(field()->toPlainText().isEmpty());
    QInputMethodEvent commit;
    commit.setCommitString("中文标注");
    QApplication::sendEvent(field(),&commit);
    QTest::keyClick(field(),Qt::Key_Space);
    QTest::keyClicks(field(),"ABC");
    QTest::keyClick(field(),Qt::Key_Return);
    QTest::keyClicks(field(),"123");
    CHECK(field()->toPlainText()=="中文标注 ABC\n123");
    if (!native) {
        field()->selectAll();
        QTest::keyClick(field(),Qt::Key_C,Qt::ControlModifier);
        CHECK(writes==0 && app.clipboard()->text()==field()->toPlainText());
    }
    click("size28");
    click("#2563eb");
    QTest::keyClick(field(),Qt::Key_Return,Qt::ControlModifier);
    CHECK(!field());
    auto withText=w.selection();
    CHECK(withText!=masked);
    QTest::mouseDClick(&w,Qt::LeftButton,{},QPoint(53,208));
    CHECK(field() && field()->toPlainText().startsWith("中文"));
    field()->setPlainText("cancel");
    QTest::keyClick(field(),Qt::Key_Escape);
    CHECK(!field() && w.selection()==withText);
    drag({53,208},{65,200});
    CHECK(w.selection()!=withText);
    click("undo");CHECK(w.selection()==withText);
    QTest::mouseDClick(&w,Qt::LeftButton,{},QPoint(53,208));
    CHECK(field());
    field()->setPlainText("修改后的文字");
    QTest::mouseClick(&w,Qt::LeftButton,{},QPoint(330,210));
    CHECK(!field() && w.selection()!=withText);
    click("undo");CHECK(w.selection()==withText);
    if(native){
        app.processEvents();
        CHECK(w.grab().save("annotation-preview.png"));
    }
    QTest::mouseClick(&w,Qt::LeftButton,{},QPoint(270,200));
    CHECK(field());
    field()->setPlainText("OK");
    click("copy");
    CHECK(writes==1 && !field() && result!=withText && result==w.selection());
    CHECK(result.pixelColor(at(170,125))==QColor("#172234"));
    return 0;
}
