#include "EditorBar.h"
#include <QButtonGroup>
#include <QMouseEvent>
#include <QHBoxLayout>
#include <QScreen>
#include <QMenu>
#include <QPainter>

namespace {
const char *icons[] = {
#include "editor_icons.inc"
};
static_assert(std::size(icons)==25);

QIcon iconAt(int i)
{
    QPixmap src;
    src.loadFromData(QByteArray::fromBase64(icons[i]),"PNG");
    QIcon icon;
    for (int n:{22,28,33,44,66,88})
        icon.addPixmap(src.scaled(n,n,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    return icon;
}
}

QIcon EditorBar::actionIcon(int index){return index>=0 && index<int(std::size(icons))?iconAt(index):QIcon();}

QIcon EditorBar::editIcon() { return iconAt(int(Tool::Pen)); }
QIcon EditorBar::splitIcon() { return iconAt(24); }

EditorBar::EditorBar(QUndoStack &history,QWidget *parent,bool reedit) : QFrame(parent)
{
    if(reedit) {
        setWindowFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::WindowDoesNotAcceptFocus);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TranslucentBackground);
    }
    setObjectName("editorBar");
    setAttribute(Qt::WA_NoMousePropagation);
    setStyleSheet(R"(
        QFrame#editorBar {background:#ffffff;border:1px solid #cfd9e7;border-radius:10px}
        QToolButton {border:1px solid transparent;border-radius:6px;background:transparent;color:#203654}
        QToolButton:hover {background:#edf3fc}
        QToolButton:checked {background:#dceaff;border-color:#a7c7ff;color:#184896}
        QToolButton#done {background:#088768}
        QToolButton#done:hover {background:#069c76}
        QToolButton#copy {background:#235acb}
        QToolButton#copy:hover {background:#163f9b}
        QToolButton:pressed {background:#bcd5ff}
    )");
    QStringList names{"move","rect","ellipse","line","arrow","mosaic","text","pen","eraser","undo","redo","cancel","pin","save","copy","more"};
    QStringList labels{"调整选区 · 方向键微调 · Tab 移动工具栏","矩形","椭圆","直线","箭头",
                       "马赛克 / 实心遮盖","文字 · 点击输入，双击修改，拖动移动","自由画笔","橡皮擦 · 不擦除遮盖",
                       "撤销 · Ctrl+Z","重做 · Ctrl+Y","取消 · Esc","悬浮贴图 · Ctrl+T","另存 PNG · Ctrl+S","复制 · Ctrl+C","更多操作 · 编号、图层、清除和放大镜"};
    if(reedit) {
        names[12]="done";
        labels[12]="完成再编辑 · Enter";
        labels[0]="查看贴图 · 双击修改文字 · Tab 移动工具栏";
    }
    for (int i=0;i<int(actions.size());i++) {
        auto *b = actions[i] = new QToolButton(this);
        b->setObjectName(names[i]);
        b->setToolTip(labels[i]);
        b->setAccessibleName(labels[i]);
        b->setFocusPolicy(Qt::NoFocus);
        const int iconIndex=i==15 ? 17 : reedit && i==12 ? 15 : reedit && i==0 ? 16 : i;
        b->setIcon(iconAt(iconIndex));
        b->setIconSize({22,22});
        if (i<9) {
            b->setCheckable(true);
            b->setAutoExclusive(true);
            connect(b,&QToolButton::clicked,this,[this,i,b]{
                select(Tool(i));
                if(i!=int(Tool::Move))emit toolPicked(b->objectName());
            });
        }
    }
    if(!reedit){
        scroll=new QToolButton(this);
        scroll->setObjectName("scroll");
        scroll->setToolTip("滚动长截图 · L · 框选正文后向上或向下滚动");
        scroll->setAccessibleName("滚动长截图");
        scroll->setIcon(iconAt(21));
        scroll->setIconSize({22,22});
        scroll->setFocusPolicy(Qt::NoFocus);
        connect(scroll,&QToolButton::clicked,this,&EditorBar::scrollRequested);
    }
    split=new QToolButton(this);
    split->setObjectName("split");
    split->setIcon(splitIcon());
    split->setIconSize({22,22});
    split->setToolTip("图片分割 · S · 等分或手动切割");
    split->setAccessibleName("图片分割");
    split->setFocusPolicy(Qt::NoFocus);
    connect(split,&QToolButton::clicked,this,&EditorBar::splitRequested);
    actions[0]->setChecked(true);
    actions[0]->setToolTip("选择标注 · Ctrl 多选或拖框 · 方向键微调 · Tab 移动工具栏");
    auto *menu=new QMenu(this);
    auto item=[&](Operation op,QString label,int icon=-1) {
        auto *action=menu->addAction(label);
        if(icon>=0)action->setIcon(iconAt(icon));
        connect(action,&QAction::triggered,this,[this,op]{emit command(op);});
        return action;
    };
    item(Callout,"编号气泡\tShift+N",20);
    item(Number,"连续编号\tN",18);
    if(reedit) {
        item(Crop,"重新裁剪\tC",19);
        item(Fork,"另存为新贴图\tCtrl+Shift+T",12);
    }
    lensAction=item(Loupe,"局部放大镜\tM");
    lensAction->setCheckable(true);
    menu->addAction("按住 H 查看原图（保留遮盖）")->setEnabled(false);
    menu->addSeparator();
    auto *duplicate=item(Duplicate,"复制标注\tCtrl+D");
    auto *remove=item(Delete,"删除标注\tDelete");
    auto *front=item(Front,"置于顶层\tCtrl+]");
    auto *back=item(Back,"置于底层\tCtrl+[");
    menu->addSeparator();
    item(Clear,"清除普通标注，保留遮盖\tCtrl+Shift+Delete");
    connect(menu,&QMenu::aboutToShow,this,[=]{
        for(auto *a:{duplicate,remove,front,back})a->setEnabled(objectStyle);
    });
    connect(actions[15],&QToolButton::clicked,this,[=]{
        auto *b=actions[15];
        menu->popup(b->mapToGlobal(QPoint(0,b->height()+4)));
    });
    actions[9]->setEnabled(history.canUndo());
    actions[10]->setEnabled(history.canRedo());
    connect(&history,&QUndoStack::canUndoChanged,actions[9],&QWidget::setEnabled);
    connect(&history,&QUndoStack::canRedoChanged,actions[10],&QWidget::setEnabled);
    connect(actions[9],&QToolButton::clicked,this,[this]{ emit historyRequested(false); });
    connect(actions[10],&QToolButton::clicked,this,[this]{ emit historyRequested(true); });
    connect(actions[11],&QToolButton::clicked,this,&EditorBar::cancelRequested);
    connect(actions[12],&QToolButton::clicked,this,reedit ? &EditorBar::doneRequested : &EditorBar::pinRequested);
    connect(actions[13],&QToolButton::clicked,this,&EditorBar::saveRequested);
    connect(actions[14],&QToolButton::clicked,this,&EditorBar::copyRequested);
    for(auto &d:dividers) {
        d=new QFrame(this);
        d->setStyleSheet("background:#d6deeb");
    }
    styles = new QWidget(this);
    auto *row = new QHBoxLayout(styles);
    row->setContentsMargins(0,0,0,0);
    row->setSpacing(1);
    auto *palette = new QButtonGroup(this);
    auto *widthGroup = new QButtonGroup(this);
    auto swatch = [&](QColor ink, int width, QString name) {
        auto *b = new QToolButton(styles);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCheckable(true);
        b->setToolTip(name);
        b->setAccessibleName(name);
        b->setObjectName(width ? QString("width%1").arg(width) : ink.name());
        b->setFixedSize(26,26);
        QPixmap px(60,60);
        px.fill(Qt::transparent);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        if (width) {
            p.setPen(QPen(ink,width*3,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(14,30,46,30);
        } else {
            p.setPen(QPen(QColor("#bfccda"),2));
            p.setBrush(ink);
            p.drawEllipse(QPoint(30,30),23,23);
        }
        p.end();
        b->setIcon(QIcon(px));
        b->setIconSize({20,20});
        (width ? widthGroup : palette)->addButton(b);
        (width ? weights : colors).append(b);
        b->setChecked(width ? width==stroke : ink==color);
        connect(b,&QToolButton::clicked,this,[this,b,ink,width]{
            if(objectStyle) {
                emit restyle(width?QColor():b==custom?b->property("ink").value<QColor>():ink,width,0);
                return;
            }
            if (width) stroke=width;
            else color=b==custom?b->property("ink").value<QColor>():ink;
            emit styleChanged();
            emit preferenceChanged(color,stroke,fontSize);
        });
        row->addWidget(b);
    };
    swatch(color,0,"红色");
    swatch(QColor("#ffb300"),0,"橙色");
    swatch(QColor("#10ab7a"),0,"绿色");
    swatch(QColor("#2563eb"),0,"蓝色");
    swatch(Qt::black,0,"黑色");
    swatch(Qt::white,0,"白色");
    swatch(color,0,"自定义默认颜色");
    custom=colors.takeLast();
    custom->setObjectName("customColor");
    custom->hide();
    colors.first()->setChecked(true);
    row->addStretch();
    for (int w:{2,4,7}) swatch(QColor("#203654"),w,QString("%1 像素").arg(w));
    auto choices=[&](QHBoxLayout *layout, QString prefix, QList<int> values, int *value) {
        auto *group=new QButtonGroup(this);
        for (int n:values) {
            auto *b=new QToolButton;
            b->setFocusPolicy(Qt::NoFocus);
            b->setCheckable(true);
            group->addButton(b);
            b->setChecked(n==*value);
            b->setObjectName(prefix+QString::number(n));
            b->setFixedSize(34,28);
            QString label;
            if (prefix=="size") {
                sizes.append(b);
                b->setText(QString::number(n));
                label=QString("字号 %1 px").arg(n);
            } else {
                QPixmap image(72,60);
                image.fill(Qt::transparent);
                QPainter p(&image);
                p.setRenderHint(QPainter::Antialiasing);
                if (prefix=="block") {
                    blocks.append(b);
                    label=n ? QString("马赛克 · %1 px").arg(n) : "实心遮盖 · 适合敏感信息";
                    const int units=n==8?6:n==16?4:n==32?2:1;
                    const int step=48/units;
                    for(int y=0;y<units;++y)for(int x=0;x<units;++x)
                        p.fillRect(12+x*step,6+y*step,step,step,
                                   (x+y)%2?QColor("#bdc9de"):QColor("#172234"));
                } else {
                    label=QString("橡皮直径 %1 px").arg(n);
                    p.setPen(QPen(QColor("#203654"),4));
                    const int radius=n==12?8:n==24?15:22;
                    p.drawEllipse(QPoint(36,30),radius,radius);
                }
                p.end();
                b->setIcon(QIcon(image));
                b->setIconSize({24,20});
            }
            b->setToolTip(label);
            b->setAccessibleName(label);
            layout->addWidget(b);
            connect(b,&QToolButton::clicked,this,[this,value,n]{
                if(objectStyle && value==&fontSize){emit restyle({},0,n);return;}
                *value=n;
                emit styleChanged();
                if(value==&fontSize)emit preferenceChanged(color,stroke,fontSize);
            });
        }
    };
    choices(row,"size",{18,28,42},&fontSize);
    auto page=[&](QWidget *&widget){
        widget=new QWidget(this);
        auto *layout=new QHBoxLayout(widget);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(6);
        layout->setAlignment(Qt::AlignCenter);
        return layout;
    };
    choices(page(maskStyles),"block",{8,16,32,0},&blockSize);
    choices(page(eraseStyles),"erase",{12,24,48},&eraserSize);
}

void EditorBar::restoreTools(QString last,int block,QColor defaultInk)
{
    blockSize=block;
    for(auto *b:blocks)b->setChecked(b->objectName()==QString("block%1").arg(block));
    for(int i=1;i<=int(Tool::Eraser);++i)
        if(i<=int(Tool::Eraser) && actions[i]->objectName()==last)select(Tool(i));
    bool preset=false;
    for(auto *b:colors)if(b->objectName()==defaultInk.name())preset=true;
    custom->setVisible(!preset);
    if(!preset){
        custom->setProperty("ink",defaultInk);
        QPixmap px(60,60);
        px.fill(Qt::transparent);
        QPainter painter(&px);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(defaultInk);
        painter.setPen(QPen(QColor("#bfccda"),2));
        painter.drawEllipse(QPoint(30,30),23,23);
        painter.end();
        custom->setIcon(QIcon(px));
        custom->setToolTip("默认颜色 "+defaultInk.name());
    }
}

void EditorBar::restoreStyle(QColor ink,int width,int size)
{
    textStyle(ink,size);
    stroke=width;
    for(auto *b:weights)b->setChecked(b->objectName()==QString("width%1").arg(width));
}

void EditorBar::textStyle(QColor ink,int size)
{
    color=ink;
    fontSize=size;
    for(auto *b:colors) b->setChecked(b->objectName()==color.name());
    if(custom->property("ink").value<QColor>()==ink)custom->setChecked(true);
    for(auto *b:sizes) b->setChecked(b->text().toInt()==size);
}

void EditorBar::selectionStyle(const Mark *m)
{
    objectStyle=m!=nullptr;
    textStyleMode=m && m->tool==Tool::Text;
    const auto ink=m?m->color:color;
    for(auto *b:weights)b->setChecked(b->objectName()==QString("width%1").arg(m?m->width-(m->number?10:0):stroke));
    for(auto *b:colors)b->setChecked(b->objectName()==ink.name());
    custom->setChecked(custom->property("ink").value<QColor>()==ink);
    for(auto *b:sizes)b->setChecked(b->text().toInt()==(textStyleMode?m->width:fontSize));
}

void EditorBar::setLensing(bool on){lensAction->setChecked(on);}

void EditorBar::select(Tool value)
{
    tool=value;
    cropMode=false;
    actions[15]->setIcon(iconAt(tool==Tool::Callout?20:tool==Tool::Number?18:17));
    if(tool==Tool::Number || tool==Tool::Callout) {
        for(int i=0;i<9;++i) {
            actions[i]->setAutoExclusive(false);
            actions[i]->setChecked(false);
            actions[i]->setAutoExclusive(true);
        }
    } else actions[int(tool)]->setChecked(true);
    emit toolChanged();
}

void EditorBar::place(QRect box,bool flipped)
{
    auto *view=parentWidget();
    if(docked)box={};
    const QRect work=isWindow()?view->screen()->availableGeometry():view->rect();
    if(isWindow()) box.translate(view->mapToGlobal(QPoint())-work.topLeft());
    const QSize screen=docked ? view->size():work.size();
    const int extra=scroll?2:1;
    const int count=int(actions.size())+extra;
    const int full=count*40+28;
    const bool compact=screen.width()<full+16;
    const int columns=compact?qBound(1,(screen.width()-16)/40,9):count;
    const int base=10+40*((count+columns-1)/columns);
    const int w=compact?columns*40+16:full;
    bool stylesOpen=tool!=Tool::Move || objectStyle;
    const int h=base+(stylesOpen?34:0);
    if(cropMode)actions[15]->setIcon(iconAt(19));
    for (int i=0;i<count;++i) {
        int slot=i>=16?9+i-16:i==15?9+extra:i>=9?i+1+extra:i;
        int x=compact ? 9+(slot%columns)*40 : 6+slot*40+(slot>=10+extra?9:0)+(slot>=12+extra?9:0);
        auto *button=i<16?actions[i]:(i==16 && scroll?scroll:split);
        button->setGeometry(x,6+40*(slot/columns),38,38);
    }
    for(int i=0;i<2;++i){
        dividers[i]->setVisible(!compact);
        dividers[i]->setGeometry((i?499:410)+40*extra,14,1,22);
    }
    bool text=tool==Tool::Text || textStyleMode;
    for(auto *b:weights) b->setVisible(!text);
    const int buttonSize=qBound(18,(w-16-9-102)/7,26);
    for(auto *b:colors)b->setFixedWidth(buttonSize);
    custom->setFixedWidth(buttonSize);
    for(auto *b:sizes) b->setVisible(text);
    styles->setVisible(stylesOpen && tool!=Tool::Mosaic && tool!=Tool::Eraser);
    maskStyles->setVisible(tool==Tool::Mosaic);
    eraseStyles->setVisible(tool==Tool::Eraser);
    for(auto *page:{styles,maskStyles,eraseStyles}) page->setGeometry(8,base,w-16,28);
    if(docked){
        setGeometry((screen.width()-w)/2,0,w,h);
        return;
    }
    int x=qBound(0,box.right()+1-w,qMax(0,screen.width()-w));
    int y=box.bottom()+13;
    if (y+h>screen.height()) y=box.top()-h-12;
    if (y<0) y=qMax(0,screen.height()-h-10);
    if(flipped) y=y+h/2<screen.height()/2 ? screen.height()-h-10 : 10;
    y=qBound(0,y,qMax(0,screen.height()-h));
    setGeometry(x+work.x(),y+work.y(),w,h);
}

void EditorBar::paintEvent(QPaintEvent *e)
{
    if(!isWindow()) {
        QFrame::paintEvent(e);
        return;
    }
    // Top-level translucent frames do not get Qt's normal styled background.
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::white);
    p.setPen(QColor("#bccbdc"));
    p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),10,10);
}

void EditorBar::mousePressEvent(QMouseEvent *e)
{
    e->accept();
}
