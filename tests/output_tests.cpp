#include "app/CaptureSession.h"
#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include "ui/PinWindow.h"
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QPlainTextEdit>
#include <QTemporaryDir>
#include <QtTest/QTest>
#include <cstdio>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed at %d: %s\n",__LINE__,#x);return 1;}}while(false)

template<class T> QList<T*> visible()
{
    QList<T*> list;
    for (auto *win:QApplication::topLevelWidgets())
        if (auto *v=qobject_cast<T*>(win); v && v->isVisible()) list.append(v);
    return list;
}

bool same(QImage a,QImage b)
{
    return !a.isNull() && a.convertToFormat(QImage::Format_ARGB32)==b.convertToFormat(QImage::Format_ARGB32);
}

int main(int argc,char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    const bool native=app.arguments().contains("--desktop-check") && app.platformName()=="windows";
    CHECK(native || app.platformName()=="offscreen");
    QTemporaryDir dir(QDir::currentPath()+"/output-XXXXXX");
    CHECK(dir.isValid());
    auto path=dir.filePath("测试 截图.png");
    QImage src(app.primaryScreen()->size()*app.devicePixelRatio(),QImage::Format_RGB32);
    src.fill(Qt::white);
    QImage copied;
    CaptureSession session([&](QScreen*){return src;},[&](const QImage &im){copied=im;return true;});
    if(!native) {
        app.clipboard()->setText("keep");
        CHECK(!session.pinClipboard());
    }
    QString outcome;
    QObject::connect(&session,&CaptureSession::completed,[&](QString text,bool){outcome=text;});
    auto start=[&]() -> Overlay* {
        session.start(0);
        if (!QTest::qWaitFor([]{return !visible<Overlay>().isEmpty();},2000)) return nullptr;
        auto *v=visible<Overlay>().first();
        QTest::mousePress(v,Qt::LeftButton,{},QPoint(30,30));
        QTest::mouseMove(v,QPoint(330,230));
        QTest::mouseRelease(v,Qt::LeftButton,{},QPoint(330,230));
        return v;
    };
    auto *v=start();
    CHECK(v);
    auto *bar=v->findChild<EditorBar*>();
    CHECK(bar);
    auto button=[&](const char *name){return bar->findChild<QToolButton*>(name);};
    auto ctrl=[](QWidget *w,Qt::Key k){QTest::keyClick(w,k,Qt::ControlModifier);};
    auto *save=button("save");
    CHECK(save && !save->icon().isNull() && !button("pin")->icon().isNull());
    auto actions=bar->findChildren<QToolButton*>(QString(),Qt::FindDirectChildrenOnly);
    CHECK(actions.size()==18 && button("scroll") && !button("scroll")->icon().isNull());
    CHECK(button("split") && !button("split")->icon().isNull());
    for(auto *a:actions) {
        CHECK(bar->rect().contains(a->geometry()));
        for(auto *b:actions) CHECK(a==b || !a->geometry().intersects(b->geometry()));
    }
    button("mosaic")->click();
    button("block0")->click();
    QTest::mousePress(v,Qt::LeftButton,{},QPoint(160,80));
    QTest::mouseMove(v,QPoint(220,130));
    QTest::mouseRelease(v,Qt::LeftButton,{},QPoint(220,130));
    auto mask=v->selection();
    CHECK(mask.pixelColor(mask.width()/2,mask.height()/3)==QColor("#172234"));
    if (!native) {
        button("text")->click();
        QTest::mouseClick(v,Qt::LeftButton,{},QPoint(50,50));
        auto *field=v->findChild<QPlainTextEdit*>();
        CHECK(field);
        field->setPlainText("C_Screen");
        ctrl(field,Qt::Key_S);
        auto dialog=[](){return visible<QFileDialog>().value(0);};
        CHECK(dialog() && !bar->isEnabled());
        auto expected=v->selection();
        dialog()->reject();
        QTest::qWait(25);
        CHECK(bar->isEnabled() && session.busy() && same(expected,v->selection()));
        ctrl(v,Qt::Key_Z); CHECK(same(v->selection(),mask));
        ctrl(v,Qt::Key_Y); CHECK(same(v->selection(),expected));
        auto choose=[&](QString file){
            auto *d=dialog();
            if (!d) return false;
            d->setDirectory(dir.path());
            d->selectFile(file);
            static_cast<QDialog*>(d)->accept();
            return !dialog();
        };
        save->click();
        CHECK(choose("wrong.jpg"));
        CHECK(session.busy() && bar->isEnabled() && !QFile::exists(dir.filePath("wrong.jpg")));
        ctrl(v,Qt::Key_S);
        CHECK(choose("测试 截图"));
        CHECK(QTest::qWaitFor([&]{return !session.busy();},4000));
        CHECK(outcome.contains("保存") && same(QImage(path),expected) && copied.isNull());
        CHECK(!PngSaver::write(path,QImage()).isEmpty() && same(QImage(path),expected));
        CHECK(!PngSaver::write(dir.filePath("missing/1.png"),src).isEmpty());
        v=start();CHECK(v);
        bar=v->findChild<EditorBar*>();CHECK(bar);
    }
    auto expected=v->selection();
    auto origin=v->selectionOrigin();
    if(native) button("pin")->click();
    else ctrl(v,Qt::Key_T);
    CHECK(!session.busy() && outcome.contains("贴图") && copied.isNull());
    QPointer<PinWindow> a=visible<PinWindow>().value(0);
    CHECK(a && same(a->image(),expected) && (a->pos()-origin).manhattanLength()<=2);
#ifdef Q_OS_WIN
    if(native) CHECK(GetWindowLongPtr(reinterpret_cast<HWND>(a->winId()),GWL_EXSTYLE)&WS_EX_TOPMOST);
#endif
    const auto before=a->size();
    auto old=a->pos();
    QTest::mousePress(a,Qt::LeftButton,{},QPoint(10,10));
    QTest::mouseMove(a,QPoint(35,35));
    QTest::mouseRelease(a,Qt::LeftButton,{},QPoint(10,10));
    CHECK((a->pos()-old-QPoint(25,25)).manhattanLength()<=2);
    QPoint anchor(30,30);
    auto global=a->mapToGlobal(anchor);
    QWheelEvent wheel(anchor,global,{},QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
    app.sendEvent(a,&wheel);
    CHECK(a->width()<before.width() && (a->mapToGlobal(QPoint(25,25))-global).manhattanLength()<=2);
    ctrl(a,Qt::Key_C);CHECK(same(copied,expected));
    if(!native){
        CHECK(app.clipboard()->text()=="keep");
        ctrl(a,Qt::Key_S);
        auto *dlg=visible<QFileDialog>().value(0);
        CHECK(dlg);
        dlg->setDirectory(dir.path());
        dlg->selectFile("pin.png");
        static_cast<QDialog*>(dlg)->accept();
        CHECK(QTest::qWaitFor([&]{return a->cursor().shape()==Qt::OpenHandCursor && QFile::exists(dir.filePath("pin.png"));},3000));
        CHECK(same(QImage(dir.filePath("pin.png")),expected));
        app.clipboard()->setImage(mask);
        CHECK(session.pinClipboard());
    } else {
        v=start();CHECK(v);
        v->findChild<QToolButton*>("pin")->click();
    }
    QTest::mouseDClick(a,Qt::LeftButton,{},anchor);
    CHECK(a->size()==before && visible<PinWindow>().size()==2);
    QTest::keyClick(a,Qt::Key_Escape);
    CHECK(QTest::qWaitFor([&]{return !a;},1000));
    CHECK(visible<PinWindow>().size()==1);
    if(!native)CHECK(same(visible<PinWindow>().first()->image(),mask));
    session.stop();
    CHECK(visible<PinWindow>().isEmpty());
    if (!native) {
        // The PNG must finish safely even when its originating window is gone.
        const auto last=dir.filePath("exit.png");
        {
            PngSaver saver;
            auto *owner=new QWidget;
            saver.choose(owner,src,[](PngSaver::Result,QString){qFatal("stale callback");});
            auto *dlg=visible<QFileDialog>().value(0);
            CHECK(dlg);
            dlg->setDirectory(dir.path());
            dlg->selectFile("exit.png");
            static_cast<QDialog*>(dlg)->accept();
            delete owner;
        }
        app.processEvents();
        CHECK(same(src,QImage(last)));
    }
    fprintf(stdout,"PASS save and pin checks (%s)\n",native?"desktop":"offscreen");
    return 0;
}
