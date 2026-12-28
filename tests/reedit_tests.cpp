#include "app/CaptureSession.h"
#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include "ui/PinWindow.h"
#include <QtWidgets>
#include <QtTest/QTest>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)

template<class T> static T *visible()
{
    for(auto *w:QApplication::topLevelWidgets())
        if (w->isVisible()) if(auto *found=qobject_cast<T*>(w))return found;
    return nullptr;
}
static void ctrl(QWidget *w,Qt::Key k){QTest::keyClick(w,k,Qt::ControlModifier);}
static void drag(QWidget *w,QPoint from,QPoint to)
{
    QTest::mousePress(w,Qt::LeftButton,{},from);
    QTest::mouseMove(w,to);
    QTest::mouseRelease(w,Qt::LeftButton,{},to);
}

static int snapshot()
{
    QImage frame(700,500,QImage::Format_RGB32);
    frame.fill(Qt::yellow);
    frame.setText("private","do not export");
    Editor original;
    original.crop=frame.rect();
    Mark note{Tool::Text,{15,15},{},Qt::red,24};
    note.text="outside";
    original.add(note);
    original.add({Tool::Line,{40,200},{380,270},Qt::black,6});
    note.text="inside";note.a={220,170};original.add(note);
    note.text="edited";original.replaceText(2,note);
    original.adjust({150,100,400,300});
    Mark cover{Tool::Mosaic,{135,95},{158,171},Qt::red,16};
    cover.solid=true;
    original.add(cover);
    original.add({Tool::Ellipse,{180,110},{240,290},Qt::red,3});
    original.history.undo();
    auto pin=original.pinDocument(frame);
    CHECK(pin.base.size()==original.crop.size() && pin.base.textKeys().isEmpty());
    CHECK(pin.image==original.render(frame));
    CHECK(pin.steps.size()==5 && pin.cursor==4);
    Editor draft;
    draft.restore(pin);
    draft.enablePreviewCache();
    CHECK(draft.history.canRedo() && draft.marks[1].text=="edited");
    CHECK(draft.render(pin.base)==pin.image);
    draft.history.undo();draft.history.undo();
    CHECK(draft.marks[1].text=="inside");
    draft.history.redo();draft.history.redo();
    CHECK(draft.render(pin.base)==pin.image);
    auto ink=draft.layer({0,0,99,111});
    CHECK(ink==draft.layer(draft.crop).copy(0,0,99,111));
    Editor edge;
    edge.crop=frame.rect();
    for(int x=0;x<128;++x) frame.setPixelColor(x,90,QColor(x,0,0));
    Mark block{Tool::Mosaic,{16,80},{105,120},Qt::black,8};
    block.prepareMask(frame);edge.add(block);
    edge.adjust({105,80,100,90});
    const auto clipped=edge.pinDocument(frame);
    CHECK(clipped.steps.size()==1 && clipped.image==edge.render(frame));
    CHECK(clipped.steps[0].after.first().mark.tiles.width()==1);
    QImage indexed(72,48,QImage::Format_Indexed8);
    indexed.setColorTable({qRgb(15,30,45)});indexed.fill(0);
    auto standalone=PinDocument::fromImage(indexed);
    CHECK(standalone.image.constBits()==standalone.base.constBits());
    CHECK(standalone.base.pixelColor(1,1)==QColor(15,30,45));
    return 0;
}

int main(int argc,char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    const bool native=app.arguments().contains("--desktop-check") && app.platformName()=="windows";
    CHECK(native || app.platformName()=="offscreen");
    CHECK(!snapshot());
    QTemporaryDir tmp(QDir::currentPath()+"/reedit-XXXXXX");CHECK(tmp.isValid());
    QImage frame(app.primaryScreen()->size()*app.devicePixelRatio(),QImage::Format_RGB32);
    frame.fill(Qt::white);
    int grabs=0,writes=0;
    QImage copied;
    bool reject=false;
    CaptureSession session([&](QScreen*){++grabs;return frame;},
        [&](const QImage &out){if(reject)return false;copied=out;++writes;return true;});
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>()!=nullptr;},2000));
    auto *v=visible<Overlay>();
    drag(v,{30,40},{350,240});
    auto button=[&](const char *name){return v->findChild<QToolButton*>(name);};
    button("arrow")->click();drag(v,{90,100},{180,161});
    button("text")->click();QTest::mouseClick(v,Qt::LeftButton,{},QPoint(65,70));
    auto *input=v->findChild<QPlainTextEdit*>();CHECK(input);
    input->setPlainText("old");ctrl(input,Qt::Key_Return);
    auto initial=v->selection();
    ctrl(v,Qt::Key_T);
    auto *pin=visible<PinWindow>();
    CHECK(pin && !session.busy() && pin->image()==initial);
    CHECK(pin->content().cursor==2);
    pin->setBehavior(65,10,false);
    QWheelEvent wheel({60,60},pin->mapToGlobal(QPoint(60,60)),{},QPoint(0,-240),
        Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
    app.sendEvent(pin,&wheel);
    auto rect=pin->geometry();
    auto opacity=pin->windowOpacity();
    QContextMenuEvent request(QContextMenuEvent::Mouse,{15,15},pin->mapToGlobal(QPoint(15,15)));
    app.sendEvent(pin,&request);
    auto *menu=pin->findChild<QMenu*>();
    CHECK(menu && menu->actions().first()->text().contains("Ctrl+E") && !menu->actions().first()->icon().isNull());
    menu->hide();menu->actions().first()->trigger();app.processEvents();
    v=visible<Overlay>();
    CHECK(v && session.busy() && v->geometry()==rect && !pin->isVisible() && v->windowOpacity()==1);
    auto *bar=v->findChild<EditorBar*>();
    CHECK(bar && bar->isWindow() && bar->isVisible() && button("undo")->isEnabled());
    CHECK(bar->grab().toImage().pixelColor(100,4)==QColor(Qt::white));
    CHECK(button("done") && !button("done")->icon().isNull() && !button("pin"));
    CHECK(v->screen()->availableGeometry().contains(bar->geometry()));
    if(native) {
        CHECK(QTest::qWaitForWindowExposed(v));
        CHECK(QTest::qWaitForWindowExposed(bar));
        CHECK(bar->grab().save("reedit-bar.png"));
    }
    session.togglePins(); session.start(0);ctrl(v,Qt::Key_T);
    CHECK(grabs==1 && !session.pinsHidden() && visible<Overlay>()==v);
    auto textPoint=QPoint(qRound(v->width()*39./320),qRound(v->height()*34./200));
    QTest::mouseDClick(v,Qt::LeftButton,{},textPoint);
    input=v->findChild<QPlainTextEdit*>();CHECK(input && input->toPlainText()=="old");
    input->setPlainText("new");ctrl(input,Qt::Key_Return);
    auto tool=[&](const char *name){button(name)->click();drag(v,{100,65},{166,121});};
    for(auto name:{"rect","ellipse","line","arrow","pen","eraser","mosaic"})tool(name);
    button("block0")->click();drag(v,{90,55},{199,139});
    tool("eraser");
    auto edited=v->selection();
    CHECK(edited!=initial && edited.size()==initial.size());
    CHECK(edited.pixelColor(edited.width()/2,edited.height()/2)==QColor("#172234"));
    reject=true;ctrl(v,Qt::Key_C);
    CHECK(writes==0 && bar->isEnabled());
    reject=false;ctrl(v,Qt::Key_C);
    CHECK(writes==1 && copied==edited && visible<Overlay>()==v && pin->image()==initial);
    if(!native){
        ctrl(v,Qt::Key_S);auto *dlg=visible<QFileDialog>();CHECK(dlg);
        dlg->reject();CHECK(bar->isEnabled());
        ctrl(v,Qt::Key_S);dlg=visible<QFileDialog>();CHECK(dlg);
        dlg->setDirectory(tmp.path());dlg->selectFile("invalid.jpg");
        static_cast<QDialog*>(dlg)->accept();
        CHECK(bar->isEnabled() && session.busy() && !QFile::exists(tmp.filePath("invalid.jpg")));
        ctrl(v,Qt::Key_S);dlg=visible<QFileDialog>();CHECK(dlg);
        dlg->setDirectory(tmp.path());dlg->selectFile("edit.png");
        static_cast<QDialog*>(dlg)->accept();
        CHECK(QTest::qWaitFor([&]{return bar->isEnabled();},4000));
        CHECK(QImage(tmp.filePath("edit.png")).convertToFormat(edited.format())==edited);
        CHECK(pin->image()==initial && session.busy());
    }
    button("done")->click();
    CHECK(!session.busy() && pin->isVisible() && pin->image()==edited);
    CHECK(pin->content().steps[2].after.first().mark.text=="new");
    CHECK(pin->geometry()==rect && pin->windowOpacity()==opacity);
    auto start=[&]{ctrl(pin,Qt::Key_E);app.processEvents();return visible<Overlay>();};
    v=start();CHECK(v && v->selection()==edited);
    ctrl(v,Qt::Key_Z);ctrl(v,Qt::Key_Z);
    auto previous=v->selection();CHECK(previous!=edited);
    QTest::keyClick(v,Qt::Key_Return);
    CHECK(pin->image()==previous && !session.busy());
    v=start();CHECK(v && button("redo")->isEnabled());
    tool("rect");CHECK(!button("redo")->isEnabled());
    QTest::keyClick(v,Qt::Key_Escape);CHECK(pin->image()==previous && !session.busy());
    v=start();CHECK(v && button("redo")->isEnabled());
    ctrl(v,Qt::Key_Y);ctrl(v,Qt::Key_Y);CHECK(v->selection()==edited);
    button("mosaic")->click();button("block0")->click();drag(v,{10,10},{92,55});
    button("move")->click();QTest::mouseDClick(v,Qt::LeftButton,{},textPoint);
    CHECK(!v->findChild<QPlainTextEdit*>());
    button("cancel")->click();CHECK(pin->image()==previous);
    if(!native){
        QImage clip(72,48,QImage::Format_ARGB32);clip.fill(Qt::transparent);
        clip.setText("private","omit");
        app.clipboard()->setImage(clip);CHECK(session.pinClipboard());
        PinWindow *second=nullptr;
        for(auto *w:app.topLevelWidgets()) if(auto *p=qobject_cast<PinWindow*>(w);p&&p!=pin)second=p;
        CHECK(second && second->image().textKeys().isEmpty());
        ctrl(second,Qt::Key_E);
        v=visible<Overlay>();CHECK(v && !button("undo")->isEnabled());
        CHECK(pin->isVisible() && v->screen()->availableGeometry().contains(v->findChild<EditorBar*>()->geometry()));
        ctrl(pin,Qt::Key_E);CHECK(visible<Overlay>()==v);
        button("arrow")->click();drag(v,{2,3},{22,14});button("done")->click();
        CHECK(second->content().cursor==1 && pin->image()==previous);
        ctrl(second,Qt::Key_E);
        v=visible<Overlay>();CHECK(v);
        ctrl(v,Qt::Key_Z);CHECK(v->selection().pixelColor(1,1).alpha()==0);
        ctrl(v,Qt::Key_Y);CHECK(v->selection()==second->image());
        ctrl(v,Qt::Key_S);auto *pending=visible<QFileDialog>();CHECK(pending);
        pending->setDirectory(tmp.path());pending->selectFile("during-exit.png");
        static_cast<QDialog*>(pending)->accept();
        session.stop();
        CHECK(QTest::qWaitFor([&]{return QFile::exists(tmp.filePath("during-exit.png"));},4000));
        app.processEvents();
        CHECK(!session.busy() && !visible<PinWindow>() && !visible<Overlay>());
        puts("PASS reedit including shutdown during save");
        return 0;
    }
    v=start();CHECK(v);session.stop();app.processEvents();
    CHECK(!session.busy() && !visible<PinWindow>() && !visible<Overlay>() && !visible<EditorBar>());
    if(native) {
        QFile report("reedit-native-result.txt");
        CHECK(report.open(QIODevice::WriteOnly|QIODevice::Truncate));
        report.write("PASS reedit; scale="+QByteArray::number(app.devicePixelRatio()));
    }
    puts("PASS reedit");
}
