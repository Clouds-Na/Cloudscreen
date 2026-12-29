#include "ScrollPanel.h"
#include "EditorBar.h"
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QScreen>
#include <QShortcut>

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
        QLabel#dimensions {font:bold 13px "Segoe UI";color:#e8f0ff;}
        QFrame#tools {background:white;border-radius:10px;}
        QPushButton {background:white;border:none;border-radius:7px;}
        QPushButton:hover {background:#e2edff;}
        QPushButton#copyLong {background:#078866;}
        QPushButton#copyLong:hover {background:#026951;}
        QScrollArea {border:1px solid #ccd5e4;background:#fff;}
        QScrollBar:vertical {width:6px;background:#e9eef7;}
        QScrollBar::handle:vertical {background:#8196b8;border-radius:3px;min-height:18px;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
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
    dimensions=new QLabel(this);dimensions->setObjectName("dimensions");
    preview=new QScrollArea(this);
    preview->setObjectName("longPreview");
    preview->setFocusPolicy(Qt::NoFocus);
    preview->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    preview->setAlignment(Qt::AlignCenter);
    thumb=new QLabel;
    thumb->setObjectName("thumbnail");
    preview->setWidget(thumb);
    connect(cancel,&QPushButton::clicked,this,&ScrollPanel::reject);
    connect(pause,&QPushButton::clicked,this,&ScrollPanel::toggle);
    connect(undo,&QPushButton::clicked,this,[this]{
        if(stitch.undo()){
            if(timer.isActive())toggle();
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
    timer.setInterval(33);
    previewTimer.setInterval(100);
    previewTimer.setSingleShot(true);
    connect(&timer,&QTimer::timeout,this,&ScrollPanel::tick);
    connect(&previewTimer,&QTimer::timeout,this,&ScrollPanel::refresh);
    connect(this,&QDialog::finished,this,[this]{timer.stop();previewTimer.stop();});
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
    int py=qMax(work.top()+36,box.top());
    int ph=qMin(work.bottom()-py-6,qMax(180,box.bottom()-py+1));
    if(underPreview)ph=qMin(ph,stripY-py-10);
    if(pw>=124 && ph>=120){
        int x=onRight?box.right()+gap:box.left()-gap-pw;
        preview->setGeometry(x,py,pw,ph);
        dimensions->setGeometry(x,py-30,pw,26);
    }else{
        preview->hide();
        dimensions->hide();
    }
    if(above>=34 && stripY>box.top()){
        int width=qMin(370,qMin(work.right()-box.left()+1,qMax(144,box.width())));
        hint->setGeometry(clampX(box.left(),width),box.top()-33,width,30);
    }else if(!vertical && !underPreview && tools->x()-work.left()>152){
        hint->setGeometry(work.left()+8,stripY,tools->x()-work.left()-14,48);
    }else if(!vertical && !underPreview && work.right()-tools->geometry().right()>152){
        hint->setGeometry(tools->geometry().right()+8,stripY,work.right()-tools->geometry().right()-14,48);
    }else if(!preview->isHidden()){
        dimensions->hide();
        hint->setGeometry(preview->x(),py-34,pw,34);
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
    message("向下滚动，截取更多内容");
    timer.start();
    return true;
}

void ScrollPanel::refresh()
{
    auto size=stitch.size();
    dimensions->setText(QString("%1 × %2 px").arg(size.width()).arg(size.height()));
    undo->setEnabled(stitch.canUndo());
    if(preview->isHidden())return;
    int w=preview->width()-9;
    auto small=stitch.preview({w,qMin(5200,qMax(preview->height(),2400000/w))});
    thumb->setPixmap(QPixmap::fromImage(small));
    thumb->resize(small.size());
    auto scroll=preview->verticalScrollBar();
    scroll->setValue(scroll->maximum());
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
    auto frame=sample();
    if(frame.isNull()){
        toggle();
        message("采集失败，点继续重试",true);
        return;
    }
    if(mismatch && frame==rejected)return;
    auto result=stitch.append(frame);
    bool recovering=mismatch;
    mismatch=false;rejected={};
    switch(result){
    case ScrollStitch::Added:
        if(!previewTimer.isActive())previewTimer.start();
        undo->setEnabled(true);
        message("已拼接，继续向下滚动");
        break;
    case ScrollStitch::Unchanged:
        if(recovering)message("已对齐，可以继续");
        break;
    case ScrollStitch::Mismatch:
        mismatch=true;rejected=frame;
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
        timer.stop();pause->setIcon(EditorBar::actionIcon(23));
        pause->setToolTip("继续");message("已暂停，仅输出已拼接部分");
    }else{
        timer.start();pause->setIcon(EditorBar::actionIcon(22));
        pause->setToolTip("暂停");message("请向下滚动");
    }
    pause->setAccessibleName(pause->toolTip());
}

void ScrollPanel::submit(Action action)
{
    if(writing)return;
    if(timer.isActive()){
        tick();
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
