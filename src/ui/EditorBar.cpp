#include "EditorBar.h"
#include <QButtonGroup>
#include <QMouseEvent>
#include <QHBoxLayout>

namespace {
const char *icons[] = {
#include "editor_icons.inc"
};
static_assert(std::size(icons)==9);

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
        QToolButton {border:1px solid transparent;border-radius:6px;background:transparent}
        QToolButton:hover {background:#edf3fc}
        QToolButton:checked {background:#dceaff;border-color:#a7c7ff}
        QToolButton#copy {background:#235acb}
        QToolButton#copy:hover {background:#163f9b}
        QToolButton:pressed {background:#bcd5ff}
    )");
    QStringList names{"move","rect","ellipse","line","arrow","undo","redo","cancel","copy"};
    QStringList labels{"调整选区 · 方向键微调 · Tab 移动工具栏","矩形","椭圆","直线","箭头",
                       "撤销 · Ctrl+Z","重做 · Ctrl+Y","取消 · Esc","复制 · Ctrl+C"};
    for (int i=0;i<9;i++) {
        auto *b = actions[i] = new QToolButton(this);
        b->setObjectName(names[i]);
        b->setToolTip(labels[i]);
        b->setAccessibleName(labels[i]);
        b->setFocusPolicy(Qt::NoFocus);
        b->setIcon(iconAt(i));
        b->setIconSize({22,22});
        if (i<5) {
            b->setCheckable(true);
            b->setAutoExclusive(true);
            connect(b,&QToolButton::clicked,this,[this,i]{ select(Tool(i)); });
        }
    }
    actions[0]->setChecked(true);
    actions[5]->setEnabled(false);
    actions[6]->setEnabled(false);
    connect(&history,&QUndoStack::canUndoChanged,actions[5],&QWidget::setEnabled);
    connect(&history,&QUndoStack::canRedoChanged,actions[6],&QWidget::setEnabled);
    connect(actions[5],&QToolButton::clicked,&history,&QUndoStack::undo);
    connect(actions[6],&QToolButton::clicked,&history,&QUndoStack::redo);
    connect(actions[7],&QToolButton::clicked,this,&EditorBar::cancelRequested);
    connect(actions[8],&QToolButton::clicked,this,&EditorBar::copyRequested);
    for(auto &d:dividers) {
        d=new QFrame(this);
        d->setStyleSheet("background:#d6deeb");
    }
    styles = new QWidget(this);
    auto *row = new QHBoxLayout(styles);
    row->setContentsMargins(0,0,0,0);
    row->setSpacing(1);
    auto *palette = new QButtonGroup(this);
    auto *weights = new QButtonGroup(this);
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
        (width ? weights : palette)->addButton(b);
        b->setChecked(width ? width==stroke : ink==color);
        connect(b,&QToolButton::clicked,this,[this,ink,width]{
            if (width) stroke=width;
            else color=ink;
        });
        row->addWidget(b);
    };
    swatch(color,0,"红色");
    swatch(QColor("#ffb300"),0,"橙色");
    swatch(QColor("#10ab7a"),0,"绿色");
    swatch(QColor("#2563eb"),0,"蓝色");
    swatch(Qt::black,0,"黑色");
    swatch(Qt::white,0,"白色");
    row->addStretch();
    for (int w:{2,4,7}) swatch(QColor("#203654"),w,QString("%1 像素").arg(w));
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
    const bool compact=screen.width()<404;
    const bool styling=tool!=Tool::Move;
    const int base=compact?90:50;
    const int w=compact?260:388;
    const int h=base+(styling?32:0);
    for (int i=0;i<9;++i) {
        int x=compact ? 11+(i%5)*48 : 6+i*40+(i>=5?9:0)+(i>=7?9:0);
        actions[i]->setGeometry(x,compact && i>=5 ? 46 : 6,38,38);
    }
    for(int i=0;i<2;++i){
        dividers[i]->setVisible(!compact);
        dividers[i]->setGeometry(i?299:210,14,1,22);
    }
    styles->setVisible(styling);
    styles->setGeometry(8,base,w-16,26);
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
