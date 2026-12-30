#include "SplitCanvas.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>

SplitCanvas::SplitCanvas(QImage source)
    :image(std::move(source)),history{SplitGrid(image.size())},draft(image.size())
{
    setObjectName("splitCanvas");
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::ClickFocus);
}

void SplitCanvas::setDirection(Qt::Orientation d)
{
    cancelDrag();
    direction=d;
    updatePointer(mapFromGlobal(QCursor::pos()));
}

void SplitCanvas::commit(const SplitGrid &next)
{
    if(grid()==next)return;
    history.erase(history.begin()+current+1,history.end());
    history.append(next);
    if(history.size()>101)history.removeFirst();
    current=int(history.size())-1;
    hovered={};
    preview=selected=-1;
    update();
    emit changed();
}

void SplitCanvas::step(int delta)
{
    cancelDrag();
    if(current+delta<0 || current+delta>=history.size())return;
    current+=delta;
    preview=selected=-1;
    hovered={};
    update();
    emit changed();
}

void SplitCanvas::divide(int rows,int columns)
{
    cancelDrag();
    SplitGrid next(image.size());
    if(next.divide(rows,columns))commit(next);
    else emit warn(QString("行数 × 列数最多 %1 张").arg(SplitGrid::maxPieces));
}

int SplitCanvas::screenAt(Qt::Orientation d,int n) const
{
    return d==Qt::Horizontal ? qRound(double(n)*height()/image.height())
                             : qRound(double(n)*width()/image.width());
}

int SplitCanvas::pixel(Qt::Orientation d,QPoint p) const
{
    return d==Qt::Horizontal ? qRound(double(p.y())*image.height()/height())
                             : qRound(double(p.x())*image.width()/width());
}

QRect SplitCanvas::displayRect(QRect pixels) const
{
    int x=screenAt(Qt::Vertical,pixels.x()),y=screenAt(Qt::Horizontal,pixels.y());
    return {x,y,screenAt(Qt::Vertical,pixels.x()+pixels.width())-x,
                screenAt(Qt::Horizontal,pixels.y()+pixels.height())-y};
}

SplitCanvas::Hit SplitCanvas::hitAt(QPoint p) const
{
    Hit hit;
    int nearest=6;
    // Where two guides cross, prefer the active direction.
    for(auto d:{direction,direction==Qt::Horizontal?Qt::Vertical:Qt::Horizontal}){
        const auto &cuts=grid().cuts(d);
        for(int i=0;i<cuts.size();++i){
            int distance=qAbs(screenAt(d,cuts[i])-(d==Qt::Horizontal?p.y():p.x()));
            if(distance<nearest){hit={d,i};nearest=distance;}
        }
    }
    return hit;
}

void SplitCanvas::updatePointer(QPoint p)
{
    hovered=rect().contains(p)?hitAt(p):Hit{};
    preview=-1;
    if(hovered.index>=0)setCursor(hovered.direction==Qt::Horizontal?Qt::SizeVerCursor:Qt::SizeHorCursor);
    else{
        setCursor(Qt::CrossCursor);
        int n=pixel(direction,p);
        if(rect().contains(p) && n>0 && n<(direction==Qt::Horizontal?image.height():image.width()))
            preview=n;
    }
    update();
}

void SplitCanvas::mousePressEvent(QMouseEvent *e)
{
    if(drag.index>=0)return;
    auto hit=hitAt(e->pos());
    auto next=grid();
    if(e->button()==Qt::RightButton){
        if(next.remove(hit.direction,hit.index))commit(next);
    }else if(e->button()==Qt::LeftButton){
        if(hit.index>=0){
            drag=hit;
            anchor=e->pos();
            draft=grid();
            preview=-1;
        }else if(next.insert(direction,pixel(direction,e->pos())))commit(next);
        else emit warn(QString("请在图内添加分割线，最多 %1 张").arg(SplitGrid::maxPieces));
    }
    updatePointer(e->pos());
}

void SplitCanvas::mouseMoveEvent(QMouseEvent *e)
{
    if(drag.index<0){updatePointer(e->pos());return;}
    const auto d=drag.direction;
    draft.move(d,drag.index,grid().cuts(d)[drag.index]+pixel(d,e->pos()-anchor));
    update();
}

void SplitCanvas::mouseReleaseEvent(QMouseEvent *e)
{
    if(drag.index<0 || e->button()!=Qt::LeftButton)return;
    mouseMoveEvent(e);
    drag={};
    commit(draft);
    updatePointer(e->pos());
}

bool SplitCanvas::cancelDrag()
{
    if(drag.index<0)return false;
    drag={};
    updatePointer(mapFromGlobal(QCursor::pos()));
    return true;
}

void SplitCanvas::leaveEvent(QEvent *)
{
    preview=-1;
    hovered={};
    update();
}

void SplitCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    auto visible=visibleRegion().boundingRect();
    if(visible.isEmpty())return;
    // Keep painter coordinates local even far down a 60,000-pixel screenshot.
    p.translate(visible.topLeft());
    const auto offset=visible.topLeft();
    const QRect local(QPoint(),visible.size());
    const double sx=double(image.width())/width(),sy=double(image.height())/height();
    p.fillRect(local,Qt::white);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(local),image,QRectF(offset.x()*sx,offset.y()*sy,local.width()*sx,local.height()*sy));
    auto &model=drag.index<0?grid():draft;
    if(selected>=0){
        const auto region=displayRect(model.piece(selected)).translated(-offset);
        p.fillRect(region.intersected(local),QColor(38,98,219,30));
    }
    auto line=[&](Qt::Orientation d,int n,bool pending,bool active){
        bool horizontal=d==Qt::Horizontal;
        int pos=screenAt(d,n)-(horizontal?offset.y():offset.x());
        if(pos<0 || pos>(horizontal?local.height():local.width()))return;
        QLine l=horizontal?QLine(0,pos,local.width(),pos):QLine(pos,0,pos,local.height());
        p.setPen(QPen(QColor(255,255,255,205),active?5:4));
        p.drawLine(l);
        p.setPen(QPen(active?QColor("#1656ce"):QColor("#ea4052"),active?3:2,
                      pending?Qt::DashLine:Qt::SolidLine));
        p.drawLine(l);
    };
    auto hot=drag.index<0?hovered:drag;
    for(auto d:{Qt::Horizontal,Qt::Vertical}){
        auto &cuts=model.cuts(d);
        for(int i=0;i<cuts.size();++i)line(d,cuts[i],false,hot.direction==d && hot.index==i);
    }
    if(preview>=0 && drag.index<0)line(direction,preview,true,false);
    if(model.count()==1)return;
    p.setRenderHint(QPainter::Antialiasing);
    for(int i=0;i<model.count();++i){
        QRect cell=displayRect(model.piece(i)).translated(-offset);
        if(!cell.intersects(local) || cell.width()<48 || cell.height()<31)continue;
        QRect badge(cell.x()+5,cell.y()+5,36,21);
        p.setPen(Qt::NoPen);
        p.setBrush(i==selected?QColor("#225ada"):QColor(20,43,78,205));
        p.drawRoundedRect(badge,5,5);
        p.setPen(Qt::white);
        p.drawText(badge,Qt::AlignCenter,QString::number(i+1));
    }
}
