#include "ScrollPanel.h"
#include "EditorBar.h"
#include "../platform/Desktop.h"
#include <QThread>
#include <QMutex>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>

#include <QWaitCondition>
#include <thread>

// Only the compositor thread touches the stitcher while native capture
// is active. The UI consumes a single replaceable preview, never a backlog.
class RegionReader final : public QThread {
public:
    struct Update {
        ScrollStitch::Result result=ScrollStitch::Unchanged;
        QImage thumbnail;
        bool changed=false,added=false;
    };
    RegionReader(QSize screen,QRect box,ScrollStitch &engine)
        : desktop(screen),pixels(box),stitch(engine){}
    ~RegionReader() override { stop(); }
    void begin(QSize target){
        bounds=target;
        finishedInput=false;
        update={};
        start();
    }
    void stop(){
        requestInterruption();
        wait();
    }
    Update take(){
        QMutexLocker guard(&lock);
        auto ready=std::move(update);
        update={};
        return ready;
    }
private:
    QSize desktop,bounds;
    QRect pixels;
    ScrollStitch &stitch;
    QMutex lock;
    QWaitCondition available;
    QList<QImage> frames;
    Update update;
    bool finishedInput=false;

    void compose(){
        QElapsedTimer clock;
        clock.start();
        bool dirty=false;
        for(;;){
            QImage frame;
            bool process=false;
            {
                QMutexLocker guard(&lock);
                while(frames.isEmpty() && !finishedInput){
                    if(!dirty)available.wait(&lock);
                    else {
                        auto remaining=16-clock.elapsed();
                        if(remaining<=0 || !available.wait(&lock,static_cast<unsigned long>(remaining)))break;
                    }
                }
                if(frames.isEmpty() && finishedInput)break;
                if(!frames.isEmpty()){
                    frame=frames.takeFirst();
                    process=true;
                }
            }
            auto result=process?stitch.append(frame):ScrollStitch::Unchanged;
            const bool added=result==ScrollStitch::Added;
            dirty|=added && !bounds.isEmpty();
            QImage thumbnail;
            if(dirty && clock.elapsed()>=16){
                thumbnail=stitch.preview(bounds);
                dirty=false;
                clock.restart();
            }
            QMutexLocker guard(&lock);
            if(!thumbnail.isNull())update.thumbnail=std::move(thumbnail);
            if(process){
                update.changed=true;
                update.added|=added;
                update.result=result;
                if(result==ScrollStitch::Limit || result==ScrollStitch::Failed){
                    requestInterruption();
                    break;
                }
            }
        }
    }

    void run() override {
        const int capacity=qBound(2,int(14000000/(qint64(pixels.width())*pixels.height())),10);
        std::thread compositor([this]{compose();});
        QImage previous;
        while(!isInterruptionRequested()){
            QElapsedTimer elapsed;elapsed.start();
            auto next=Desktop::captureNativeRegion(desktop,pixels);
            if(next.isNull() || next!=previous){
                QMutexLocker guard(&lock);
                // Under load retain both ends and progressively thin the middle.
                if(frames.size()>=capacity)frames.removeAt(frames.size()/2);
                frames.append(next);
                previous=next;
                available.wakeOne();
            }
            if(next.isNull())break;
            auto delay=10-elapsed.elapsed();
            if(delay>0)msleep(delay);
        }
        {
            QMutexLocker guard(&lock);
            finishedInput=true;
            available.wakeAll();
        }
        compositor.join();
        frames.clear();
    }
};

ScrollPanel::~ScrollPanel(){if(reader)reader->stop();}

void ScrollPanel::useNativeRegion(QSize desktop,QRect pixels)
{
    reader=std::make_unique<RegionReader>(desktop,pixels,stitch);
}

ScrollPanel::ScrollPanel(Grab capture)
    : QDialog(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint),
      sample(std::move(capture))
{
    setObjectName("scrollPanel");
    setWindowTitle("Cloudscreen · 长截图");
    setAttribute(Qt::WA_QuitOnClose,false);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TranslucentBackground);
    setStyleSheet(R"(
        QWidget#shade {background:rgba(12,20,34,144);}
        QLabel {font:14px "Microsoft YaHei UI";color:white;background:transparent;}
        QFrame#tools {background:white;border-radius:10px;}
        QPushButton {background:white;border:none;border-radius:7px;}
        QPushButton:hover {background:#e2edff;}
        QPushButton#copyLong {background:#078866;}
        QPushButton#copyLong:hover {background:#026951;}
    )");
    auto shade=new QWidget(this);
    shade->setObjectName("shade");
    tools=new QFrame(this);
    tools->setObjectName("tools");
    auto add=[&](QString id,QString label,int icon){
        auto b=new QPushButton(tools);
        b->setObjectName(id);b->setAutoDefault(false);b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(label);b->setAccessibleName(label);
        b->setIcon(EditorBar::actionIcon(icon));b->setIconSize({22,22});
        return b;
    };
    undo=add("undoLong","撤回上一段",9);
    pause=add("pauseLong","暂停",22);
    auto edit=add("editLong","编辑长图",7);
    auto pin=add("pinLong","钉到桌面",12);
    auto save=add("saveLong","保存 PNG",13);
    auto cancel=add("cancelLong","取消",11);
    auto copy=add("copyLong","完成并复制",15);
    hint=new QLabel(this);hint->setObjectName("scrollHint");
    thumb=new QLabel(this);
    thumb->setObjectName("thumbnail");
    thumb->setAlignment(Qt::AlignLeft|Qt::AlignTop);
    connect(cancel,&QPushButton::clicked,this,&ScrollPanel::reject);
    connect(pause,&QPushButton::clicked,this,&ScrollPanel::toggle);
    connect(undo,&QPushButton::clicked,this,[this]{
        if(timer.isActive())toggle();
        if(stitch.undo()){
            refresh();
            message("已撤回，回滚后点继续");
        }
    });
    connect(copy,&QPushButton::clicked,this,[this]{submit(Copy);});
    connect(save,&QPushButton::clicked,this,[this]{submit(Save);});
    connect(pin,&QPushButton::clicked,this,[this]{submit(Pin);});
    connect(edit,&QPushButton::clicked,this,[this]{submit(Edit);});
    connect(new QShortcut(QKeySequence::Copy,this),&QShortcut::activated,copy,&QPushButton::click);
    connect(new QShortcut(QKeySequence::Save,this),&QShortcut::activated,save,&QPushButton::click);
    timer.setTimerType(Qt::PreciseTimer);
    timer.setInterval(8);
    previewTimer.setInterval(24);
    previewTimer.setSingleShot(true);
    connect(&timer,&QTimer::timeout,this,&ScrollPanel::tick);
    connect(&previewTimer,&QTimer::timeout,this,&ScrollPanel::refresh);
    connect(this,&QDialog::finished,this,[this]{timer.stop();previewTimer.stop();if(reader)reader->stop();});
}

bool ScrollPanel::arrange(QRect area)
{
    auto screenRect=screen()->geometry();
    setGeometry(screenRect);
    auto work=screen()->availableGeometry().translated(-screenRect.topLeft());
    auto box=area.translated(-screenRect.topLeft()).adjusted(-1,-1,1,1);
    // The hole is native: the underlying application receives wheel and
    // pointer events directly. No synthetic input or global hooks.
    setMask(QRegion(rect()).subtracted(box));
    findChild<QWidget*>("shade")->setGeometry(rect());
    auto buttons=tools->findChildren<QPushButton*>();
    int bw=buttons.size()*40+8;
    int right=work.right()-box.right(),left=box.left()-work.left();
    int below=work.bottom()-box.bottom(),above=box.top()-work.top();
    bool onRight=right>=210 || right>=left;
    int space=onRight?right:left;
    const bool underPreview=below<60 && above<60 && space>=bw+26;
    bool vertical=below<60 && above<60 && !underPreview;
    if(vertical && (space<66 || work.height()<bw))return false;
    if(!vertical && work.width()<bw)return false;
    auto clampX=[&](int x,int width){return qBound(work.left(),x,work.right()+1-width);};
    int stripY=below>=60?box.bottom()+10:box.top()-58;
    if(underPreview){
        stripY=work.bottom()-54;
        tools->setGeometry(onRight?box.right()+14:box.left()-14-bw,stripY,bw,48);
    }else if(vertical){
        tools->setGeometry(onRight?box.right()+10:box.left()-58,
                           qBound(work.top(),box.center().y()-bw/2,work.bottom()+1-bw),48,bw);
    }else tools->setGeometry(clampX(box.right()+1-bw,bw),stripY,bw,48);
    for(int i=0;i<buttons.size();++i)
        buttons[i]->setGeometry(vertical?5:5+i*40,vertical?5+i*40:5,38,38);
    int gap=vertical?68:14;
    int pw=qMin(400,space-gap-12);
    int py=work.top()+6;
    int ph=qMin(work.bottom()-py-6,qMax(180,box.bottom()-py+1));
    if(underPreview)ph=qMin(ph,stripY-py-10);
    if(pw>=124 && ph>=120){
        int x=onRight?box.right()+gap:box.left()-gap-pw;
        previewBounds=QRect(x,py,pw,ph);
    }else{
        thumb->hide();
    }
    if(above>=34 && stripY>box.top()){
        int width=qMin(370,qMin(work.right()-box.left()+1,qMax(144,box.width())));
        hint->setGeometry(clampX(box.left(),width),box.top()-33,width,30);
    }else if(!vertical && !underPreview && tools->x()-work.left()>152){
        hint->setGeometry(work.left()+8,stripY,tools->x()-work.left()-14,48);
    }else if(!vertical && !underPreview && work.right()-tools->geometry().right()>152){
        hint->setGeometry(tools->geometry().right()+8,stripY,work.right()-tools->geometry().right()-14,48);
    }else if(!previewBounds.isEmpty()){
        hint->setGeometry(previewBounds.x(),py,previewBounds.width(),34);
        previewBounds.adjust(0,36,0,0);
    }else {
        hint->setGeometry(work.left(),work.top(),work.width(),30);
    }
    hint->setWordWrap(true);
    return true;
}

bool ScrollPanel::begin(QRect area)
{
    if(!arrange(area) || stitch.append(sample())!=ScrollStitch::Added)return false;
    show();
    refresh();
    message("向上或向下滚动，截取更多内容");
    if(reader)reader->begin(previewBounds.size()*devicePixelRatioF());
    timer.start();
    return true;
}

void ScrollPanel::refresh()
{
    undo->setEnabled(stitch.canUndo());
    if(previewBounds.isEmpty())return;
    showThumbnail(stitch.preview(previewBounds.size()*devicePixelRatioF()));
}

void ScrollPanel::showThumbnail(QImage small)
{
    if(small.isNull())return;
    const qreal dpr=devicePixelRatioF();
    small.setDevicePixelRatio(dpr);
    thumb->setPixmap(QPixmap::fromImage(small));
    const auto extent=QSize(qCeil(small.width()/dpr),qCeil(small.height()/dpr));
    auto x=previewBounds.left();
    if(previewBounds.right()<width()/2)x=previewBounds.right()+1-extent.width();
    thumb->setGeometry(x,previewBounds.bottom()+1-extent.height(),extent.width(),extent.height());
}

void ScrollPanel::message(QString text,bool warning)
{
    if(hint->text()==text)return;
    hint->setStyleSheet(warning?"color:#ffe0aa":"color:white");
    hint->setText(text);
    tools->setToolTip(text);
}

void ScrollPanel::tick()
{
    if(!reader){consume(sample());return;}
    auto ready=reader->take();
    if(ready.added)undo->setEnabled(true);
    showThumbnail(std::move(ready.thumbnail));
    if(ready.changed)report(ready.result);
}

void ScrollPanel::consume(const QImage &frame)
{
    if(frame.isNull()){
        toggle();
        message("采集失败，点继续重试",true);
        return;
    }
    if(mismatch && frame==rejected)return;
    auto result=stitch.append(frame);
    rejected=result==ScrollStitch::Mismatch?frame:QImage();
    report(result);
}

void ScrollPanel::report(ScrollStitch::Result result)
{
    bool recovering=mismatch;
    mismatch=false;
    switch(result){
    case ScrollStitch::Added:
        if(!reader && !previewTimer.isActive())previewTimer.start();
        undo->setEnabled(true);
        message("已拼接，可继续上下滚动");
        break;
    case ScrollStitch::Revisited:
        message("此处已截取，可继续上下滚动");
        break;
    case ScrollStitch::Unchanged:
        if(recovering)message("已对齐，可以继续");
        break;
    case ScrollStitch::Mismatch:
        mismatch=true;
        message("未拼接，请往回滚一点",true);
        break;
    case ScrollStitch::Limit:
        toggle();
        message("已到上限，请保存当前长图",true);
        break;
    case ScrollStitch::Failed:
        toggle();
        message("内存不足，请保存当前长图",true);
        break;
    }
}

void ScrollPanel::toggle()
{
    mismatch=false;rejected={};
    if(timer.isActive()){
        if(reader){reader->stop();reader->take();refresh();}
        timer.stop();pause->setIcon(EditorBar::actionIcon(23));
        pause->setToolTip("继续");message("已暂停，仅输出已拼接部分");
    }else{
        if(reader)reader->begin(previewBounds.size()*devicePixelRatioF());
        timer.start();pause->setIcon(EditorBar::actionIcon(22));
        pause->setToolTip("暂停");message("请向上或向下滚动");
    }
    pause->setAccessibleName(pause->toolTip());
}

void ScrollPanel::submit(Action action)
{
    if(writing)return;
    if(timer.isActive()){
        if(reader)reader->stop();
        tick();
        if(reader && timer.isActive())consume(sample());
        if(!timer.isActive())return;
        bool missed=mismatch;
        toggle();
        if(missed){
            message("末屏未拼接，再次点击仅输出已拼接部分",true);
            return;
        }
    }
    auto image=stitch.render();
    if(image.isNull()){message("生成失败，请撤回一段后重试",true);return;}
    writing=true;
    setEnabled(false);
    emit output(image,action);
}

void ScrollPanel::resume(QString error)
{
    writing=false;
    setEnabled(true);
    message(error.isEmpty()?"已暂停，可继续滚动或输出":error,!error.isEmpty());
}

void ScrollPanel::reject()
{
    if(!writing)QDialog::reject();
}
