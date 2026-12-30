#include "app/CaptureSession.h"
#include "app/TrayController.h"
#include "ui/SplitDialog.h"
#include "ui/SplitCanvas.h"
#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include "ui/PinWindow.h"
#include <QtWidgets>
#include <QtTest/QTest>

#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)

template<class T> T *visible(){
    for(auto w:QApplication::topLevelWidgets())
        if(w->isVisible())if(auto view=qobject_cast<T*>(w))return view;
    return nullptr;
}

static QImage sample()
{
    QImage page(803,2399,QImage::Format_ARGB32);
    page.fill(Qt::white);
    QPainter p(&page);
    p.setRenderHint(QPainter::Antialiasing);
    for(int n=0;n<6;++n){
        p.save();
        p.translate(0,n*400);
        p.fillRect(0,0,803,74,QColor("#f3f6fb"));
        p.setFont(QFont("Microsoft YaHei UI",16,QFont::Bold));
        p.setPen(QColor("#193356"));
        p.drawText(30,47,QString("城市漫步   /   第 %1 天").arg(n+1));
        p.setFont(QFont("Microsoft YaHei UI",12));
        for(int i=0;i<4;++i){
            int y=112+i*81;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor::fromHsv((n*73+i*29)%360,128,218));
            p.drawEllipse(30,y-18,36,36);
            p.setPen(QColor("#425776"));
            p.drawText(88,y+9,QStringList{"河畔公园 · 南门","图书馆 · 新书展区","文化街 · 步行区","海滨绿道 · 观景台"}[(n+i)%4]);
            p.drawText(655,y+9,QString("%1:%2").arg(9+i*2).arg(10+n+i));
            p.fillRect(88,y+39,675,1,QColor("#dce6f2"));
        }
        p.restore();
    }
    p.end();
    page.setPixelColor(802,2398,QColor(13,51,77,96));
    return page;
}

static int model(const QImage &image)
{
    QTemporaryDir dir;
    CHECK(dir.isValid());
    SplitGrid g(image.size());
    CHECK(!g.divide(0,1) && !g.divide(30,30) && g.count()==1);
    CHECK(!g.insert(Qt::Horizontal,0) && !g.insert(Qt::Vertical,image.width()));
    CHECK(g.insert(Qt::Vertical,405) && !g.insert(Qt::Vertical,405));
    CHECK(g.insert(Qt::Vertical,22) && g.insert(Qt::Horizontal,991));
    CHECK(g.count()==6 && g.piece(4)==QRect(22,991,383,1408));
    CHECK(g.move(Qt::Vertical,0,500) && g.piece(1).width()==1);
    CHECK(g.remove(Qt::Vertical,1) && g.count()==4);
    CHECK(!SplitGrid(QSize(2,2)).divide(3,1));
    QStringList folders;
    for(auto dims:{QSize(1,6),QSize(3,3),QSize(5,2),QSize(6,1)}){
        int cols=dims.width(),rows=dims.height();
        CHECK(g.divide(rows,cols) && g.count()==rows*cols);
        auto batch=PngSaver::writePieces(dir.path(),image,g);
        CHECK(batch.error.isEmpty() && batch.files.size()==rows*cols);
        CHECK(!folders.contains(batch.folder));
        folders<<batch.folder;
        QImage restored(image.size(),image.format());
        restored.fill(Qt::transparent);
        QPainter p(&restored);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        int y=0,idx=0;
        for(int r=0;r<rows;++r){
            int x=0,h=0;
            for(int c=0;c<cols;++c){
                const auto file=batch.files[idx++];
                CHECK(file.endsWith(QString("%1.png").arg(idx,3,10,QChar('0'))));
                QImage piece(file);
                CHECK(!piece.isNull() && qAbs(piece.width()-803./cols)<1 && qAbs(piece.height()-2399./rows)<1);
                p.drawImage(x,y,piece);
                x+=piece.width();h=piece.height();
            }
            CHECK(x==image.width());
            y+=h;
        }
        p.end();
        CHECK(y==image.height() && restored==image);
    }
    CHECK(!PngSaver::writePieces(dir.filePath("missing"),image,g).error.isEmpty());
    return 0;
}

static int interactive(QImage page,bool preview)
{
    QImage copied;
    QTemporaryDir dir;
    CHECK(dir.isValid());
    SplitDialog d(page,[&](const QImage &piece){copied=piece;return true;},nullptr,SplitDialog::Capture);
    d.resize(preview?QSize(980,700):QSize(750,540));
    d.show();
    QTest::qWait(50);
    auto canvas=d.findChild<SplitCanvas*>();
    auto bar=d.findChild<QScrollArea*>()->verticalScrollBar();
    auto list=d.findChild<QListWidget*>();
    auto button=[&](QString name){return d.findChild<QToolButton*>(name);};
    CHECK(canvas && list && bar->isVisible() && bar->value()==0 && !button("savePieces")->isEnabled());
    button("six")->click();
    CHECK(canvas->grid().count()==6 && list->count()==6);
    QTest::qWait(20);
    if(preview)d.grab().save("split-six.png");
    list->setCurrentRow(5);
    button("copyTile")->click();
    CHECK(copied==page.copy(0,1999,803,400));
    CHECK(bar->value()>0);
    button("nine")->click();
    CHECK(canvas->grid().count()==9 && list->count()==9);
    button("fitAll")->click();
    QTest::qWait(25);
    CHECK(!bar->isVisible());
    if(preview)d.grab().save("split-grid.png");
    button("clearCuts")->click();
    QPoint at(canvas->width()/2,canvas->height()/2);
    QTest::mouseMove(canvas,at);
    CHECK(canvas->grid().count()==1);
    QTest::mouseClick(canvas,Qt::LeftButton,{},at);
    CHECK(canvas->grid().rows()==2 && canvas->grid().columns()==1);
    auto first=canvas->grid();
    auto dest=at+QPoint(0,50);
    QTest::mousePress(canvas,Qt::LeftButton,{},at);
    QTest::mouseMove(canvas,dest);
    QTest::mouseRelease(canvas,Qt::LeftButton,{},dest);
    CHECK(canvas->grid().piece(0).height()>first.piece(0).height());
    button("undoCut")->click();
    CHECK(canvas->grid()==first);
    button("redoCut")->click();
    button("vertical")->click();
    QTest::mouseClick(canvas,Qt::LeftButton,{},at);
    CHECK(canvas->grid().count()==4);
    QTest::mouseClick(canvas,Qt::RightButton,{},at);
    CHECK(canvas->grid().count()==2);
    d.findChild<QSpinBox*>("rows")->setValue(2);
    d.findChild<QSpinBox*>("cols")->setValue(4);
    button("applyGrid")->click();
    CHECK(canvas->grid().count()==8);
    button("savePieces")->click();
    auto picker=visible<QFileDialog>();
    CHECK(picker);
    picker->reject();
    CHECK(canvas->grid().count()==8 && !button("openFolder")->isVisible());
    d.saveTo(dir.filePath("missing"));
    CHECK(QTest::qWaitFor([&]{return d.isEnabled();},3000));
    CHECK(!button("copyFiles")->isVisible() && canvas->grid().count()==8);
    button("savePieces")->click();
    picker=visible<QFileDialog>();
    CHECK(picker);
    picker->setDirectory(dir.path());
    picker->selectFile(dir.path());
    static_cast<QDialog*>(picker)->accept();
    CHECK(!d.isEnabled());
    d.reject();
    CHECK(d.isVisible());
    CHECK(QTest::qWaitFor([&]{return d.isEnabled() && button("copyFiles")->isVisible();},5000));
    CHECK(button("finishSplit")->isVisible());
    button("copyFiles")->click();
    auto urls=QApplication::clipboard()->mimeData()->urls();
    CHECK(urls.size()==8 && QImage(urls.last().toLocalFile())==page.copy(canvas->grid().piece(7)));
    CHECK(QFileInfo(urls.last().toLocalFile()).dir().absolutePath().startsWith(dir.path()+"/"));
    if(preview)d.grab().save("split-saved.png");
    button("clearCuts")->click();
    CHECK(!button("copyFiles")->isVisible() && !button("finishSplit")->isVisible());
    d.reject();
    return 0;
}

static int sessionFlow(const QImage &page)
{
    QImage copy;
    CaptureSession session([&](QScreen *s){
        return page.scaled(s->size()*s->devicePixelRatio());
    },[&](const QImage &image){copy=image;return true;});
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1000));
    auto view=visible<Overlay>();
    QTest::mousePress(view,Qt::LeftButton,{},QPoint(20,30));
    QTest::mouseRelease(view,Qt::LeftButton,{},QPoint(320,275));
    auto bar=view->findChild<EditorBar*>();
    CHECK(bar);
    bar->select(Tool::Line);
    QTest::mousePress(view,Qt::LeftButton,{},QPoint(40,47));
    QTest::mouseRelease(view,Qt::LeftButton,{},QPoint(200,80));
    auto original=view->selection();
    // PinDocument reprojects vector marks into cropped coordinates. Keep a
    // separate baseline for that renderer as well as the selection renderer.
    auto expectedPin=view->pinDocument().image;
    bar->findChild<QToolButton*>("split")->click();
    auto split=visible<SplitDialog>();
    CHECK(split && !view->isVisible() && session.busy());
    split->findChild<QToolButton*>("six")->click();
    split->findChild<QListWidget*>()->setCurrentRow(0);
    split->findChild<QToolButton*>("copyTile")->click();
    CHECK(copy==original.copy(0,0,original.width(),original.height()/6));
    split->reject();
    CHECK(view->isVisible() && bar->isEnabled() && view->selection()==original);
    QTest::keyClick(view,Qt::Key_S);
    CHECK(visible<SplitDialog>());
    visible<SplitDialog>()->reject();
    QTest::keyClick(view,Qt::Key_T,Qt::ControlModifier);
    auto pin=visible<PinWindow>();
    CHECK(pin && !session.busy());
    auto pinned=pin->image();
    CHECK(pinned==expectedPin);
    emit pin->splitRequested();
    CHECK(session.busy() && visible<SplitDialog>() && !pin->isVisible());
    auto pane=visible<SplitDialog>();
    pane->findChild<QToolButton*>("nine")->click();
    pane->findChild<QListWidget*>()->setCurrentRow(4);
    pane->findChild<QToolButton*>("copyTile")->click();
    CHECK(copy==expectedPin.copy(expectedPin.width()/3,expectedPin.height()/3,
         expectedPin.width()*2/3-expectedPin.width()/3,expectedPin.height()*2/3-expectedPin.height()/3));
    visible<SplitDialog>()->reject();
    CHECK(pin->isVisible() && !session.busy() && pin->image()==pinned);
    session.start(0);
    CHECK(QTest::qWaitFor([]{return visible<Overlay>();},1000));
    view=visible<Overlay>();
    QTest::mousePress(view,Qt::LeftButton,{},QPoint(20,30));
    QTest::mouseRelease(view,Qt::LeftButton,{},QPoint(320,275));
    QTest::keyClick(view,Qt::Key_S);
    pane=visible<SplitDialog>();
    CHECK(pane);
    pane->findChild<QToolButton*>("six")->click();
    pane->findChild<QListWidget*>()->setCurrentRow(1);
    pane->findChild<QToolButton*>("copyTile")->click();
    auto exported=copy;
    pane->findChild<QToolButton*>("finishSplit")->click();
    CHECK(!session.busy() && !visible<Overlay>() && !visible<SplitDialog>() && copy==exported);
    session.splitImage(page);
    CHECK(session.busy() && visible<SplitDialog>());
    session.stop();
    CHECK(!session.busy() && !visible<SplitDialog>());
    return 0;
}

static int trayFlow(const QImage &page)
{
    CaptureSession session;
    TrayController controller(session);
    auto tray=controller.findChild<QSystemTrayIcon*>();
    CHECK(tray && tray->contextMenu());
    auto menu=tray->contextMenu();
    QApplication::clipboard()->setImage(page);
    menu->findChild<QAction*>("splitClipboard")->trigger();
    CHECK(visible<SplitDialog>() && session.busy());
    visible<SplitDialog>()->reject();
    QTemporaryDir dir;
    CHECK(dir.isValid());
    QString path=dir.filePath("本地图片.jpg");
    CHECK(page.save(path));
    menu->findChild<QAction*>("splitFile")->trigger();
    auto picker=visible<QFileDialog>();
    CHECK(picker);
    picker->setDirectory(dir.path());
    picker->selectFile(path);
    static_cast<QDialog*>(picker)->accept();
    CHECK(QTest::qWaitFor([&]{return visible<SplitDialog>();},1500));
    CHECK(visible<SplitDialog>()->findChild<SplitCanvas*>()->grid().size()==page.size());
    visible<SplitDialog>()->reject();
    CHECK(!session.busy());
    return 0;
}

int main(int argc,char **argv)
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    CHECK(app.platformName()=="offscreen");
    QFontDatabase::addApplicationFont(qEnvironmentVariable("SystemRoot")+"/Fonts/msyh.ttc");
    QFontDatabase::addApplicationFont(qEnvironmentVariable("SystemRoot")+"/Fonts/msyhbd.ttc");
    const auto page=sample();
    CHECK(!model(page));
    CHECK(!interactive(page,app.arguments().contains("--preview")));
    CHECK(!sessionFlow(page));
    CHECK(!trayFlow(page));
    return 0;
}
