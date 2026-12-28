#include "Overlay.h"
#include "EditorBar.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QToolTip>
#include <algorithm>

QPointF Overlay::displayPoint(QPoint pt) const
{
    return {pt.x()*qreal(width())/frame.width(),pt.y()*qreal(height())/frame.height()};
}

QList<QPoint> Overlay::knobs(const Mark &m) const
{
    if(m.tool==Tool::Arrow || m.tool==Tool::Line)return {m.a,m.b};
    if(m.tool!=Tool::Rect && m.tool!=Tool::Ellipse)return {};
    auto r=m.bounds();
    return {r.topLeft(),{r.center().x(),r.top()},r.topRight(),{r.right(),r.center().y()},
            r.bottomRight(),{r.center().x(),r.bottom()},r.bottomLeft(),{r.left(),r.center().y()}};
}

void Overlay::selectObjects(QSet<int> ids)
{
    picked.clear();
    const Mark *first=nullptr;
    for(const auto &m:std::as_const(doc.marks)) {
        if(!m.ordinary() || !ids.contains(m.id))continue;
        picked.insert(m.id);
        if(!first)first=&m;
    }
    bar->selectionStyle(first);
    update();
}

void Overlay::drawObjects(QPainter &p) const
{
    if(peek || !bar)return;
    p.save();
    p.setClipRect(displayBox());
    p.setRenderHint(QPainter::Antialiasing);
    for(const auto &m:doc.marks)if(picked.contains(m.id)) {
        auto r=m.bounds();
        QRectF box(displayPoint(r.topLeft()),displayPoint(r.bottomRight()));
        p.setPen(QPen(QColor("#287aff"),1,Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(box.adjusted(-4,-4,4,4));
        if(picked.size()==1){
            p.setBrush(Qt::white);
            p.setPen(QPen(QColor("#2168d5"),1.5));
            for(auto pt:knobs(m))p.drawEllipse(displayPoint(pt),4,4);
        }
    }
    if(drag==Drag::Marquee){
        p.setPen(QPen(QColor("#2074eb"),1,Qt::DashLine));
        p.setBrush(QColor(38,120,241,35));
        p.drawRect(QRectF(anchor,lastPointer).normalized());
    }
    p.restore();
}

QPoint Overlay::constrainedPoint(QPoint start,QPoint end,Tool tool) const
{
    const auto d=end-start;
    int x=d.x()<0?-1:1,y=d.y()<0?-1:1;
    if(tool==Tool::Line || tool==Tool::Arrow){
        QLineF line(start,end);
        int angle=qRound(line.angle()/45.)*45;
        if(angle%180==0)return {end.x(),start.y()};
        if(angle%90==0)return {start.x(),end.y()};
    } else if(tool!=Tool::Rect && tool!=Tool::Ellipse)return end;
    int length=qMax(qAbs(d.x()),qAbs(d.y()));
    length=qMin(length,x>0?doc.crop.right()-start.x():start.x()-doc.crop.left());
    length=qMin(length,y>0?doc.crop.bottom()-start.y():start.y()-doc.crop.top());
    return start+QPoint(x*length,y*length);
}

static QPoint limited(const QList<Mark> &marks,const QSet<int> &ids,QRect crop,QPoint delta)
{
    QRect bounds;
    for(const auto &m:marks)if(ids.contains(m.id))bounds|=m.bounds().intersected(crop);
    if(bounds.isEmpty())return {};
    return {qBound(crop.left()-bounds.left(),delta.x(),crop.right()-bounds.right()),
            qBound(crop.top()-bounds.top(),delta.y(),crop.bottom()-bounds.bottom())};
}

bool Overlay::objectPress(QMouseEvent *e)
{
    bool multi=e->modifiers().testFlag(Qt::ControlModifier);
    auto pos=pixel(anchor);
    if(bar->cropMode) {
        handle=handleAt(anchor);
        drag=handle.isNull()?Drag::Crop:Drag::Resize;
        return true;
    }
    if(!doc.crop.contains(pos))return false;
    control=-1;
    if(!multi && picked.size()==1) {
        for(const auto &m:std::as_const(doc.marks))if(picked.contains(m.id)){
            auto pts=knobs(m);
            for(int i=0;i<pts.size();++i)
                if(QLineF(displayPoint(pts[i]),anchor).length()<=7) {control=i;break;}
        }
    }
    if(control<0){
        int index=doc.hit(pos,qBound(1,qRound(qreal(frame.width())/width()),14));
        if(index<0) {
            if(multi){drag=Drag::Marquee;lastPointer=anchor;return true;}
            selectObjects({});
            bar->place(displayBox().toAlignedRect(),toolbarFlipped);
            return false;
        }
        int id=doc.marks[index].id;
        if(multi) {
            auto ids=picked;
            if(ids.contains(id))ids.remove(id);else ids.insert(id);
            selectObjects(ids);sync();return true;
        }
        if(!picked.contains(id))selectObjects({id});
        const auto &mark=doc.marks[index];
        if(picked.size()==1 && mark.hasNote() && mark.bubble().contains(pos))control=-2;
    }
    originalMarks=doc.marks;
    drag=Drag::Objects;
    return true;
}

void Overlay::transformObjects(QPointF pos)
{
    auto end=pixel(pos);
    end.setX(qBound(doc.crop.left(),end.x(),doc.crop.right()));
    end.setY(qBound(doc.crop.top(),end.y(),doc.crop.bottom()));
    auto next=originalMarks;
    auto delta=limited(next,picked,doc.crop,end-pixel(anchor));
    for(auto &m:next)if(picked.contains(m.id)){
        if(control==-2){
            if(end!=pixel(anchor)){
                m.b+=end-pixel(anchor);
                m.fitNote(doc.crop,false);
            }
            continue;
        }
        if(control<0) { m.translate(delta);continue; }
        const auto before=m.bounds();
        const auto oldA=m.a,oldB=m.b;
        if(end==pixel(anchor)) continue;
        if(m.tool==Tool::Line || m.tool==Tool::Arrow){
            if(constrain)end=constrainedPoint(control?m.a:m.b,end,m.tool);
            if(control)m.b=end;else m.a=end;
        }else {
            QRect r=before;
            if(control==0||control>=6)r.setLeft(end.x());
            if(control>=2 && control<=4)r.setRight(end.x());
            if(control<=2)r.setTop(end.y());
            if(control>=4 && control<=6)r.setBottom(end.y());
            m.a=r.topLeft();m.b=r.bottomRight();
        }
        if(!m.valid()){m.a=oldA;m.b=oldB;continue;}
        if(!m.holes.isEmpty()){
            QTransform t;
            if(m.tool==Tool::Line || m.tool==Tool::Arrow){
                QLineF oldLine(oldA,oldB),line(m.a,m.b);
                t.translate(m.a.x(),m.a.y());
                t.rotate(oldLine.angle()-line.angle());
                const double scale=line.length()/oldLine.length();
                t.scale(scale,scale);
                t.translate(-oldA.x(),-oldA.y());
            }else {
                t.translate(m.a.x(),m.a.y());
                t.scale(qreal(m.b.x()-m.a.x())/(before.width()-1),
                        qreal(m.b.y()-m.a.y())/(before.height()-1));
                t.translate(-before.x(),-before.y());
            }
            m.holes=t.map(m.holes);
        }
    }
    doc.marks=std::move(next);doc.invalidate();update();
}

void Overlay::operate(int op)
{
    if(!bar || writing || drag!=Drag::None)return;
    finishText(true);
    if(op==EditorBar::Fork){if(reedit)submit(Output::Pin);return;}
    if(op==EditorBar::Loupe){
        pointer=mapFromGlobal(QCursor::pos());
        magnifier=!magnifier;
        bar->setLensing(magnifier);update();return;
    }
    if(op==EditorBar::Callout){bar->select(Tool::Callout);return;}
    if(op==EditorBar::Number){bar->select(Tool::Number);return;}
    if(op==EditorBar::Crop && reedit){
        bool on=!bar->cropMode;
        bar->select(Tool::Move);
        bar->cropMode=on;sync();
        if(on)QToolTip::showText(mapToGlobal(rect().center()),"拖动框选或调整边缘，按 C 返回标注，完成后保留裁内内容",this);
        return;
    }
    auto next=doc.marks;
    auto chosen=[&](const Mark &m){return picked.contains(m.id)&&m.ordinary();};
    if(op==EditorBar::Clear || op==EditorBar::Delete){
        next.removeIf([&](const Mark &m){return op==EditorBar::Clear?m.ordinary():chosen(m);});
        selectObjects({});
    }else if(op==EditorBar::Duplicate){
        auto d=limited(next,picked,doc.crop,{12,12});
        if(d.isNull())d=limited(next,picked,doc.crop,{-12,-12});
        int n=doc.nextNumber();
        for(auto m:std::as_const(doc.marks))if(chosen(m)){
            m.id=0;m.translate(d);if(m.number)m.number=n++;
            next.append(m);
        }
        int size=doc.marks.size();
        doc.change(next);
        QSet<int> ids;
        for(int i=size;i<doc.marks.size();++i)ids.insert(doc.marks[i].id);
        selectObjects(ids);sync();return;
    }else if(op==EditorBar::Front || op==EditorBar::Back){
        std::stable_partition(next.begin(),next.end(),[&](const Mark &m){
            return op==EditorBar::Back?chosen(m):!chosen(m);
        });
    }
    doc.change(next);
}

void Overlay::applyWidth(Mark &m,int preset) const
{
    if(m.tool==Tool::Number){
        m.width=10+preset;
        if(m.hasNote())m.fitNote(doc.crop,false);
        return;
    }
    if(m.tool==Tool::Text || m.tool==Tool::Eraser || m.tool==Tool::Mosaic)return;
    m.width=preset;
    const qreal zoom=width()*devicePixelRatioF()/frame.width();
    m.strokePixels=screenWidth ? preset/zoom : 0;
}

void Overlay::bindOperations()
{
    connect(bar,&EditorBar::command,this,[this](EditorBar::Operation op){operate(op);});
    connect(bar,&EditorBar::restyle,this,[this](QColor ink,int width,int size){
        auto next=doc.marks;
        for(auto &m:next)if(picked.contains(m.id)){
            if(ink.isValid())m.color=ink;
            if(width)applyWidth(m,width);
            if(size && m.tool==Tool::Text)m.width=size;
        }
        doc.change(next);
    });
}

bool Overlay::objectKey(QKeyEvent *e)
{
    const auto key=e->key();
    auto mods=e->modifiers();
    if(mods==Qt::ShiftModifier && key==Qt::Key_N){operate(EditorBar::Callout);return true;}
    if(mods==Qt::NoModifier){
        if(key==Qt::Key_H){peek=true;update();return true;}
        if(key==Qt::Key_M){if(!e->isAutoRepeat())operate(EditorBar::Loupe);return true;}
        if(key==Qt::Key_N){operate(EditorBar::Number);return true;}
        if(key==Qt::Key_C && reedit){operate(EditorBar::Crop);return true;}
        if(key==Qt::Key_Delete){operate(EditorBar::Delete);return true;}
        if(!picked.isEmpty() && key>=Qt::Key_Left && key<=Qt::Key_Down){
            QPoint step((key==Qt::Key_Right)-(key==Qt::Key_Left),(key==Qt::Key_Down)-(key==Qt::Key_Up));
            auto next=doc.marks;
            step=limited(next,picked,doc.crop,step);
            for(auto &m:next)if(picked.contains(m.id))m.translate(step);
            doc.change(next);return true;
        }
    }
    if(mods==Qt::ControlModifier){
        if(key==Qt::Key_D){operate(EditorBar::Duplicate);return true;}
        if(key==Qt::Key_BracketRight){operate(EditorBar::Front);return true;}
        if(key==Qt::Key_BracketLeft){operate(EditorBar::Back);return true;}
    }
    if(mods==(Qt::ControlModifier|Qt::ShiftModifier)){
        if(key==Qt::Key_Delete){operate(EditorBar::Clear);return true;}
        if(key==Qt::Key_T && reedit){operate(EditorBar::Fork);return true;}
    }
    return false;
}

void Overlay::keyReleaseEvent(QKeyEvent *e)
{
    if(e->key()==Qt::Key_H && !e->isAutoRepeat()){peek=false;update();}
    QDialog::keyReleaseEvent(e);
}

void Overlay::focusOutEvent(QFocusEvent *e)
{
    peek=false;
    update();
    QDialog::focusOutEvent(e);
}
