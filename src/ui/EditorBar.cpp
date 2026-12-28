#include "EditorBar.h"
#include <QButtonGroup>
#include <QMouseEvent>
#include <QHBoxLayout>

namespace {
const char *icons[] = {
#include "editor_icons.inc"
};
static_assert(std::size(icons)==15);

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

EditorBar::EditorBar(QUndoStack &history,QWidget *parent) : QFrame(parent)
{
    setObjectName("editorBar");
    setAttribute(Qt::WA_NoMousePropagation);
    setStyleSheet(R"(
        QFrame#editorBar {background:#ffffff;border:1px solid #cfd9e7;border-radius:10px}
        QToolButton {border:1px solid transparent;border-radius:6px;background:transparent;color:#203654}
        QToolButton:hover {background:#edf3fc}
        QToolButton:checked {background:#dceaff;border-color:#a7c7ff;color:#184896}
        QToolButton#copy {background:#235acb}
        QToolButton#copy:hover {background:#163f9b}
        QToolButton:pressed {background:#bcd5ff}
    )");
    QStringList names{"move","rect","ellipse","line","arrow","mosaic","text","pen","eraser","undo","redo","cancel","pin","save","copy"};
    QStringList labels{"调整选区 · 方向键微调 · Tab 移动工具栏","矩形","椭圆","直线","箭头",
                       "马赛克 / 实心遮盖","文字 · 点击输入，双击修改，拖动移动","自由画笔","橡皮擦 · 不擦除遮盖",
                       "撤销 · Ctrl+Z","重做 · Ctrl+Y","取消 · Esc","悬浮贴图 · Ctrl+T","另存 PNG · Ctrl+S","复制 · Ctrl+C"};
    for (int i=0;i<int(actions.size());i++) {
        auto *b = actions[i] = new QToolButton(this);
        b->setObjectName(names[i]);
        b->setToolTip(labels[i]);
        b->setAccessibleName(labels[i]);
        b->setFocusPolicy(Qt::NoFocus);
        b->setIcon(iconAt(i));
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
    actions[0]->setChecked(true);
    actions[9]->setEnabled(false);
    actions[10]->setEnabled(false);
    connect(&history,&QUndoStack::canUndoChanged,actions[9],&QWidget::setEnabled);
    connect(&history,&QUndoStack::canRedoChanged,actions[10],&QWidget::setEnabled);
    connect(actions[9],&QToolButton::clicked,this,[this]{ emit historyRequested(false); });
    connect(actions[10],&QToolButton::clicked,this,[this]{ emit historyRequested(true); });
    connect(actions[11],&QToolButton::clicked,this,&EditorBar::cancelRequested);
    connect(actions[12],&QToolButton::clicked,this,&EditorBar::pinRequested);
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
        if(actions[i]->objectName()==last)select(Tool(i));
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

void EditorBar::select(Tool value)
{
    tool=value;
    actions[int(tool)]->setChecked(true);
    emit toolChanged();
}

void EditorBar::place(QRect box)
{
    const QSize screen=parentWidget()->size();
    const int count=int(actions.size());
    const int full=count*40+28;
    const bool compact=screen.width()<full+16;
    const int columns=compact?qBound(1,(screen.width()-16)/40,8):count;
    const int base=10+40*((count+columns-1)/columns);
    const int w=compact?columns*40+16:full;
    const int h=base+(tool!=Tool::Move?34:0);
    for (int i=0;i<count;++i) {
        int x=compact ? 9+(i%columns)*40 : 6+i*40+(i>=9?9:0)+(i>=11?9:0);
        actions[i]->setGeometry(x,6+40*(i/columns),38,38);
    }
    for(int i=0;i<2;++i){
        dividers[i]->setVisible(!compact);
        dividers[i]->setGeometry(i?459:370,14,1,22);
    }
    for(auto *b:weights) b->setVisible(tool!=Tool::Text);
    const int buttonSize=qBound(18,(w-16-9-102)/7,26);
    for(auto *b:colors)b->setFixedWidth(buttonSize);
    custom->setFixedWidth(buttonSize);
    for(auto *b:sizes) b->setVisible(tool==Tool::Text);
    styles->setVisible(tool!=Tool::Move && tool!=Tool::Mosaic && tool!=Tool::Eraser);
    maskStyles->setVisible(tool==Tool::Mosaic);
    eraseStyles->setVisible(tool==Tool::Eraser);
    for(auto *page:{styles,maskStyles,eraseStyles}) page->setGeometry(8,base,w-16,28);
    int x=qBound(0,box.right()+1-w,qMax(0,screen.width()-w));
    int y=box.bottom()+13;
    if (y+h>screen.height()) y=box.top()-h-12;
    if (y<0) y=qMax(0,screen.height()-h-10);
    setGeometry(x,y,w,h);
}

void EditorBar::mousePressEvent(QMouseEvent *e)
{
    e->accept();
}
