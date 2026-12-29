#include "app/Settings.h"
#include "ui/SettingsWindow.h"
#include "ui/PinWindow.h"
#include "ui/EditorBar.h"
#include "ui/Overlay.h"
#include <QtWidgets>
#include <QtTest/QTest>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);return 1;} }while(false)

static void drag(QWidget *w,QPoint a,QPoint b)
{
    QTest::mousePress(w,Qt::LeftButton,{},a);
    QTest::mouseRelease(w,Qt::LeftButton,{},b);
}

static void note(Overlay &view,QPoint point,const QString &label)
{
    QTest::keyClick(&view,Qt::Key_N,Qt::ShiftModifier);
    QTest::mouseClick(&view,Qt::LeftButton,{},point);
    auto *edit=qobject_cast<QPlainTextEdit*>(view.focusWidget());
    if(!edit)qFatal("Missing note field");
    edit->setPlainText(label);
    QTest::keyClick(edit,Qt::Key_Return,Qt::ControlModifier);
}

static int editor()
{
    const auto scale=qApp->devicePixelRatio();
    QImage frame(QSize(360,240)*scale,QImage::Format_RGB32);
    frame.fill(Qt::white);
    Overlay view(frame);
    view.resize(720,480);
    view.setScreenWidth(true);
    view.beginReedit(PinDocument::fromImage(frame));
    view.show();
    qApp->processEvents();
    auto *bar=view.findChild<EditorBar*>();
    CHECK(bar);
    bar->select(Tool::Line);
    drag(&view,{30,40},{580,40});
    Editor e;
    e.restore(view.pinDocument());
    CHECK(e.marks.size()==1 && qAbs(e.marks[0].penWidth()-2)<0.01);
    view.setScreenWidth(false);
    drag(&view,{30,80},{580,80});
    note(view,{100,200},"");
    note(view,{100,200},"修改按钮");
    e.restore(view.pinDocument());
    CHECK(e.marks.size()==3 && e.marks[1].penWidth()==4);
    auto n=e.marks.last();
    CHECK(n.number==1 && n.hasNote() && e.crop.contains(n.bubble()));
    bar->select(Tool::Move);
    auto p=(n.bubble().center()*(2./scale));
    drag(&view,p,p+QPoint(0,50));
    e.restore(view.pinDocument());
    auto moved=e.marks.last();
    CHECK(moved.a==n.a && moved.b.y()>n.b.y());
    QTest::mouseDClick(&view,Qt::LeftButton,{},moved.bubble().center()*(2./scale));
    auto *edit=qobject_cast<QPlainTextEdit*>(view.focusWidget());
    CHECK(edit && edit->toPlainText()==n.text);
    edit->setPlainText("换个颜色");
    QTest::keyClick(edit,Qt::Key_Return,Qt::ControlModifier);
    e.restore(view.pinDocument());
    CHECK(e.marks.last().text=="换个颜色");
    e.history.undo();
    CHECK(e.marks.last().text==n.text);
    e.history.redo();
    CHECK(e.render(frame)==view.selection());
    note(view,{697,451},"第二条说明\n需要换行");
    e.restore(view.pinDocument());
    CHECK(e.marks.last().number==2 && e.crop.contains(e.marks.last().bubble()));
    return 0;
}

// Render only our demo data and real widgets. No desktop or clipboard access.
static int showcase(QString directory)
{
    QImage f(1140,640,QImage::Format_RGB32);
    QPainter p(&f);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient sky(0,0,1140,640);
    sky.setColorAt(0,QColor("#89bbfe"));sky.setColorAt(1,QColor("#b7eada"));
    p.fillRect(f.rect(),sky);
    p.setPen(Qt::NoPen);p.setBrush(Qt::white);
    p.drawRoundedRect(QRect(76,72,988,400),16,16);
    auto label=[&](int x,int y,int size,QString s,QColor color,bool bold=false){
        QFont font("Microsoft YaHei UI");font.setPixelSize(size);font.setBold(bold);
        p.setFont(font);p.setPen(color);p.drawText(x,y,s);
    };
    label(120,130,25,"访问趋势",QColor("#102749"),true);
    label(120,166,16,"近 7 天   /   页面浏览量",QColor("#68809d"));
    label(866,130,19,"+ 26.5%",QColor("#088768"),true);
    label(965,130,16,"本周",QColor("#68809d"));
    for(int i=0;i<4;++i){
        p.setPen(QColor("#e3edf6"));p.drawLine(120,210+60*i,1020,210+60*i);
    }
    QPainterPath graph;
    graph.moveTo(120,357);graph.cubicTo(180,357,213,274,270,274);
    graph.cubicTo(323,274,363,310,420,310);
    graph.cubicTo(485,310,497,206,570,206);
    graph.cubicTo(625,206,660,287,720,287);
    graph.cubicTo(773,287,814,330,870,330);
    graph.cubicTo(942,330,968,225,1020,225);
    QLinearGradient area(0,200,0,395);area.setColorAt(0,QColor("#aacbff"));area.setColorAt(1,QColor("#f7faff"));
    auto fill=graph;fill.lineTo(1020,390);fill.lineTo(120,390);
    p.fillPath(fill,area);p.setPen(QPen(QColor("#2465df"),5));p.setBrush(Qt::NoBrush);p.drawPath(graph);
    for(int i=0;i<7;i++)label(110+149*i,432,15,QString("周")+QString("一二三四五六日").at(i),QColor("#68809d"));
    p.end();
    Overlay v(f);v.resize(f.size());v.setAttribute(Qt::WA_DontShowOnScreen);v.show();
    qApp->processEvents();
    drag(&v,{52,48},{1088,496});
    auto bar=v.findChild<EditorBar*>();CHECK(bar);
    bar->findChild<QToolButton*>("width7")->click();
    note(v,{570,206},"周四达到峰值");
    note(v,{870,330},"周六回落，检查投放记录");
    qApp->processEvents();
    CHECK(v.grab().save(directory+"/capture.png"));
    return 0;
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setApplicationName("Cloudscreen");
    app.setApplicationVersion("3.0.1");
    QTemporaryDir temp;
    CHECK(temp.isValid());
    auto file=temp.filePath("settings.json"), ini=temp.filePath("login.ini");
    Settings s(file,ini,GlobalHotkey::Backend::Isolated);
    CHECK(s.get().keys[0]==QKeySequence("Ctrl+Alt+A") && !s.get().allowThrough && !s.get().screenWidth);
    SettingsWindow window(&s);
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.resize(940,666);
    window.openPage(SettingsWindow::General);
    app.processEvents();
    if(argc==2)CHECK(window.grab().save(QString(argv[1])+"/settings.png"));
    window.openPage(SettingsWindow::Pins);
    auto allow=window.findChild<QAbstractButton*>("allowThrough");
    auto right=window.findChild<QAbstractButton*>("rightRestore");
    CHECK(allow && right && !right->isEnabled());
    allow->click();
    CHECK(right->isEnabled() && right->isChecked());
    right->click();
    window.findChild<QComboBox*>("lineMode")->setCurrentIndex(1);
    auto prefs=Settings(file,ini).get();
    CHECK(prefs.allowThrough && !prefs.rightRestore && prefs.screenWidth);
    right->click();
    app.processEvents();
    if(argc==2)CHECK(window.grab().save(QString(argv[1])+"/pins.png"));
    window.hide();
    QImage image(200,100,QImage::Format_RGB32);image.fill(Qt::white);
    PinWindow pin(image);
    pin.setInputOptions(true,false);
    pin.setThrough(true);
    pin.setInputOptions(false,true);
    CHECK(!pin.through());
    prefs.keys[0]=QKeySequence("Ctrl+Alt+J");
    CHECK(s.apply(prefs).isEmpty() && Settings(file,ini).get().keys[0]==prefs.keys[0]);
    if(argc==2)CHECK(!showcase(argv[1]));
    else CHECK(!editor());
    return 0;
}
