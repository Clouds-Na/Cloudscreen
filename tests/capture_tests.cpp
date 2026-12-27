#include "app/CaptureSession.h"
#include "app/TrayController.h"
#include "ui/TestWindow.h"
#include "ui/Overlay.h"
#include "ui/EditorBar.h"
#include "core/Selection.h"
#include <QApplication>
#include <QClipboard>
#include <QScreen>
#include <QTimer>
#include <QTextEdit>
#include <QTextBlock>
#include <QMimeData>
#include <QtTest/QTest>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr,"Line %d failed: %s\n",__LINE__,#expr);return 1;} } while(false)

// QTextEdit requires an explicit image handler for image-only clipboard data.
class ImageEditor final : public QTextEdit {
    bool canInsertFromMimeData(const QMimeData *data) const override {
        return data->hasImage();
    }
    void insertFromMimeData(const QMimeData *data) override {
        textCursor().insertImage(qvariant_cast<QImage>(data->imageData()));
    }
};

static Overlay *activeOverlay()
{
    for (auto *w : QApplication::topLevelWidgets())
        if (w->isVisible() && dynamic_cast<Overlay*>(w)) return static_cast<Overlay*>(w);
    return nullptr;
}

static int exercise(bool native)
{
    auto *screen = QApplication::primaryScreen();
    CHECK(screen);
    auto *clip = QApplication::clipboard();
    QWidget backdrop(nullptr,Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    if (native) {
        backdrop.setScreen(screen);
        backdrop.setStyleSheet("background:#2378cc");
        backdrop.showFullScreen();
        CHECK(QTest::qWaitForWindowExposed(&backdrop));
    } else {
        CHECK(QApplication::platformName()=="offscreen");
        clip->setText("unchanged");
    }
    bool failGrab = !native, failWrite = false;
    QImage source, output;
    int grabs=0;
    CaptureSession session([&](QScreen *s){
        ++grabs;
        if (failGrab) return QImage();
        return native ? Desktop::capture(s) : source;
    },[&](const QImage &img){
        if (failWrite) return false;
        output=img;
        return native || Desktop::copy(img);
    });
    TrayController controller(session);
    controller.start(false);
    TestWindow *window = nullptr;
    for (auto *widget : QApplication::topLevelWidgets())
        if (auto *w = dynamic_cast<TestWindow*>(widget)) window = w;
    CHECK(window);
    TestWindow &launcher = *window;
    if (native) {
        launcher.setWindowFlag(Qt::WindowStaysOnTopHint);
        launcher.show();
    }
    CHECK(QTest::qWaitForWindowExposed(&launcher));
    auto begin = [&]() -> Overlay * {
        launcher.startButton.click();
        launcher.startButton.click();
        if (!QTest::qWaitFor([]{return activeOverlay()!=nullptr;},2000)) return nullptr;
        return activeOverlay();
    };
    if (native) {
        QWidget marker(&backdrop);
        marker.setGeometry(60,60,96,96);
        marker.setStyleSheet("background:#f24532");
        marker.show();
        QTest::qWait(400);
        Overlay *w=begin();
        CHECK(w && QTest::qWaitForWindowExposed(w));
        CHECK(w->geometry()==screen->geometry());
        backdrop.setStyleSheet("background:#173243");
        QTest::qWait(100);
        QTest::mousePress(w,Qt::LeftButton,{},QPoint(20,20));
        QTest::mouseMove(w,w->rect().bottomRight()-QPoint(20,20));
        QTest::mouseRelease(w,Qt::LeftButton,{},w->rect().bottomRight()-QPoint(20,20));
        CHECK(w->isVisible() && w->findChild<EditorBar*>() && output.isNull());
        QTest::keyClick(w,Qt::Key_C,Qt::ControlModifier);
        CHECK(!output.isNull() && launcher.isVisible());
        // A top-left marker catches bottom-up scanlines and swapped channels.
        auto ratio=screen->devicePixelRatio();
        CHECK(output.pixelColor(qRound(80*ratio),qRound(80*ratio))==QColor("#f24532"));
        QRect mismatch;
        for(int y=0;y<output.height();y+=8)
            for(int x=0;x<output.width();x+=8) {
                if (x<150*ratio && y<150*ratio) continue;
                if(output.pixelColor(x,y)!=QColor("#2378cc")) mismatch |= QRect(x,y,1,1);
            }
        if (!mismatch.isEmpty())
            fprintf(stderr,"Unexpected pixels inside %d,%d %dx%d\n",mismatch.x(),mismatch.y(),mismatch.width(),mismatch.height());
        CHECK(mismatch.isEmpty());
        printf("Windows captured %dx%d, original color retained, launcher absent\n",output.width(),output.height());
        return 0;
    }
    launcher.startButton.click();
    CHECK(QTest::qWaitFor([&]{return launcher.isVisible();},1500));
    CHECK(launcher.status.text().contains("无法采集"));
    failGrab=false;
    const auto view=screen->size();
    source=QImage(view,QImage::Format_RGB32);
    source.fill(Qt::yellow);
    for (int i=0;i<4;++i) {
        auto *w=begin();
        CHECK(w && !launcher.isVisible());
        QTest::mouseClick(w,Qt::LeftButton,{},QPoint(40,40));
        CHECK(w->isVisible());
        if (i>=2) QTest::mousePress(w,Qt::LeftButton,{},QPoint(30,30));
        if (i%2) QTest::mouseClick(w,Qt::RightButton,{},QPoint(70,70));
        else QTest::keyClick(w,Qt::Key_Escape);
        CHECK(launcher.isVisible() && !activeOverlay() && clip->text()=="unchanged");
    }
    CHECK(grabs==5);
    CHECK(pixelBounds({1705,958},{1707,960},{1707,960},{2560,1440})==QRect(2557,1437,3,3));
    CHECK(pixelBounds({-20,-20},{2000,1100},{1707,960},{2560,1440})==QRect(0,0,2560,1440));
    for(int i=-1;i<10;++i) {
        failWrite=i<0;
        const qreal scale=i%2 ? 1.5 : 1.0;
        source=QImage(view*scale,QImage::Format_RGB32);
        for(int y=0;y<source.height();++y)
            for(int x=0;x<source.width();++x)
                source.setPixel(x,y,qRgb(x%256,y%256,180+i));
        auto *w=begin();
        CHECK(w && w->size()==view);
        QPoint a(40,60),b(240,180);
        if(i&2) std::swap(a,b);
        QTest::mousePress(w,Qt::LeftButton,{},a);
        QTest::mouseMove(w,b);
        auto painted=w->grab().toImage();
        CHECK(painted.pixelColor(10,10).blue()<150);
        // QWidget::grab returns physical pixels, mouse positions are logical.
        CHECK(painted.pixelColor(QPoint(120,120)*painted.devicePixelRatio()).blue()==180+i);
        QTest::mouseRelease(w,Qt::LeftButton,{},b);
        CHECK(activeOverlay()==w && !launcher.isVisible() && w->findChild<EditorBar*>());
        QTest::keyClick(w,Qt::Key_C,Qt::ControlModifier);
        if(failWrite) {
            CHECK(w->isVisible() && session.busy() && clip->text()=="unchanged");
            failWrite=false;
            QTest::mouseClick(w->findChild<QToolButton*>("copy"),Qt::LeftButton);
            CHECK(clip->image()==output && !output.isNull());
        } else {
            auto expected=source.copy(int(40*scale),int(60*scale),int(200*scale),int(120*scale));
            CHECK(clip->image()==expected);
            ImageEditor editor;
            QTest::keyClick(&editor,Qt::Key_V,Qt::ControlModifier);
            auto block=editor.document()->begin();
            CHECK(!block.begin().atEnd());
            auto format=block.begin().fragment().charFormat().toImageFormat();
            CHECK(format.isValid());
            auto data=editor.document()->resource(QTextDocument::ImageResource,QUrl(format.name()));
            CHECK(data.value<QImage>()==expected);
            CHECK(launcher.status.text().contains("已复制"));
        }
        CHECK(!activeOverlay() && launcher.isVisible());
    }
    CHECK(grabs==16);
    return 0;
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    int result=1;
    QTimer::singleShot(0,[&]{
        result=exercise(app.arguments().contains("--desktop-check"));
        app.exit(result);
    });
    app.exec();
    return result;
}
