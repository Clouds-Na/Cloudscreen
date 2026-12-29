#include <QtWidgets>
#include <QtTest/QTest>
#include "ui/ScrollPanel.h"
#include "platform/Desktop.h"
#include <windows.h>
class Page final:public QWidget {
public:
 QImage page;
 int offset=0;
 void paintEvent(QPaintEvent*)override{
   QPainter p(this);p.scale(1./devicePixelRatioF(),1./devicePixelRatioF());
   p.drawImage(0,-offset,page);
 }
};
int main(int argc,char **argv){
 QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
 auto screen=app.primaryScreen();
 const auto size=screen->size()*screen->devicePixelRatio();
 auto d=screen->devicePixelRatio();
 Page source;
 source.setWindowFlags(Qt::WindowStaysOnTopHint|Qt::FramelessWindowHint|Qt::Tool);
 source.setAttribute(Qt::WA_ShowWithoutActivating);
 const int w=qRound(804/d),h=qRound(576/d);
 source.setGeometry(90,95,w,h);
 if(argc!=2)return 2;
 QDir folder(argv[1]);
 QFile log(folder.filePath("live-results.txt"));
 if(!log.open(QIODevice::WriteOnly))return 1;
 QTextStream out(&log);
 int lost=0;
 for(int i=0;i<4;i++)for(int mode=0;mode<3;++mode){
    source.page=QImage(folder.filePath(QString("doc%1.png").arg(i))).convertToFormat(QImage::Format_RGB32);
    if(source.page.isNull())return 8;
    const int rate=i%2?6:3,end=6200;
    QList<int> stops;
    if(mode==0)stops={0,end};
    if(mode==1)stops={end,0};
    if(mode==2)stops={3100,4400,1800,end,0,3000};
    source.offset=stops.takeFirst();source.show();source.repaint();QTest::qWait(180);
    RECT r;GetWindowRect((HWND)source.winId(),&r);
    QRect rect(r.left,r.top,r.right-r.left,r.bottom-r.top);
    auto grab=[&]{return Desktop::captureRegion(screen,rect);};
    if(grab()!=source.page.copy(QRect(QPoint(0,source.offset),rect.size()))){out<<"fixture hidden";return 5;}
    ScrollPanel panel(grab);panel.useNativeRegion(size,rect);
    QImage image;
    QObject::connect(&panel,&ScrollPanel::output,[&](QImage im,ScrollPanel::Action){image=im;});
    if(!panel.begin(source.geometry()))return 4;
    QTest::qWait(160);
    QElapsedTimer time;QList<int> gaps;int previous=0;
    int start=source.offset,leg=0;
    auto thumb=panel.findChild<QLabel*>("thumbnail");
    if(!thumb)return 9;
    QList<int> previewGaps;
    int lastUpdate=0;
    qint64 lastKey=thumb->pixmap().cacheKey();
    QEventLoop loop;
    QTimer step;step.setTimerType(Qt::PreciseTimer);step.setInterval(16);
    QObject::connect(&step,&QTimer::timeout,[&]{
        int now=time.elapsed();
        if(thumb->pixmap().cacheKey()!=lastKey){
            lastKey=thumb->pixmap().cacheKey();
            previewGaps<<now-lastUpdate;
            lastUpdate=now;
        }
        gaps<<now-previous;previous=now;
        int dest=stops.first();
        int distance=qBound(0,(now-leg)*rate,qAbs(dest-start));
        source.offset=start+(dest>start?distance:-distance);source.repaint();
        if(source.offset==dest){
            start=stops.takeFirst();
            if(stops.isEmpty())loop.quit();
            // Allow the capture thread to see the exact turning point.
            else leg=now+60;
        }
    });
    time.start();step.start();loop.exec();step.stop();
    QTest::qWait(220);
    auto copy=panel.findChild<QPushButton*>("copyLong");copy->click();
    bool confirmed=image.isNull();if(confirmed)copy->click();
    panel.accept();
    source.hide();
    std::sort(gaps.begin(),gaps.end());
    auto correct=source.page.copy(0,0,rect.width(),end+rect.height());
    std::sort(previewGaps.begin(),previewGaps.end());
    bool ok=correct==image && !previewGaps.isEmpty() && !confirmed;
    if(!ok)lost++;
    out<<"scene "<<i<<" "<<(mode==0?"down":mode==1?"up":"turns")<<" speed "<<rate*1000<<" frame intervals p95/max "<<gaps[gaps.size()*95/100]<<"/"<<gaps.last()
       <<" preview p95 ms "<<previewGaps.value(previewGaps.size()*95/100)
       <<" produced "<<image.height()<<" expected "<<correct.height()<<" exact "<<ok<<" extra confirmation "<<confirmed<<Qt::endl;
 }
 return lost;
}
