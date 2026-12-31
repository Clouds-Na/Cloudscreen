#include "Overlay.h"
#include <QKeyEvent>
#include <algorithm>

void Overlay::hoverWindow(QPointF pos)
{
    int next=-1;
    const QPoint point=sample(pos);
    if(rect().contains(pos.toPoint())){
        for(int i=0;i<windows.size();++i){
            if(windows[i].bounds.contains(point)){next=i;break;}
        }
    }
    if(next==hovered && (next<0 || (selected.contains(point) && !emptyHint)))return;

    const auto old=badge(displayBox());
    if(next!=hovered){
        hovered=next;
        pending=false;
        appLabel=next>=0?WindowDetector::appName(windows[next]):QString();
    }
    level=0;
    layers.clear();
    emptyHint=false;
    changeSelection(hovered<0?QRect():windows[hovered].bounds.intersected(frame.rect()));
    update(old | badge(displayBox()));
}

void Overlay::chooseLayer(int direction)
{
    const QRect old=badge(displayBox());
    if(level==0 && direction>0){
        const QRect bounds=windows[hovered].bounds.intersected(frame.rect());
        layers={bounds};
        const auto here=sample(pointer);
        const int gap=qMax(4,qRound(6*devicePixelRatioF()));
        QList<QRect> hits;
        for(const auto &rect:regionCache.value(hovered)){
            auto box=rect.intersected(bounds);
            if(box.contains(here) && box.width()>=8*gap && box.height()>=4*gap)
                hits<<box;
        }
        // Keep one nested chain under the pointer. Omit near-identical wrappers.
        auto area=[](QRect r){return qint64(r.width())*r.height();};
        std::stable_sort(hits.begin(),hits.end(),[&](QRect a,QRect b){return area(a)<area(b);});
        QList<QRect> chain;
        for(const auto &box:hits){
            if(bounds.width()-box.width()<gap && bounds.height()-box.height()<gap)continue;
            if(!chain.isEmpty()){
                auto child=chain.last();
                if(!box.contains(child) ||
                   (box.width()-child.width()<gap && box.height()-child.height()<gap))continue;
            }
            chain<<box;
        }
        for(auto it=chain.crbegin();it!=chain.crend();++it)layers<<*it;
    }
    pending=false;
    emptyHint=direction>0 && layers.size()==1;
    level=direction<0?qMax(0,level-1):(level+1)%int(layers.size());
    if(!layers.isEmpty())changeSelection(layers[level]);
    update(old | badge(displayBox()));
}

void Overlay::switchLevel(bool back)
{
    if(hovered<0 || drag!=Drag::None || bar || writing)return;
    if(back || regionCache.contains(hovered)){
        chooseLayer(back?-1:1);
        return;
    }
    const auto old=badge(displayBox());
    pending=true;
    update(old | badge(displayBox()));
    // At most one outstanding lookup per capture. A second Tab over another
    // window queues that window instead of creating a backlog of workers.
    if(loading>=0)return;
    loading=hovered;
    lookup(windows[loading],this,[this,index=loading](QList<QRect> regions){
        loading=-1;
        if(bar || writing || drag!=Drag::None)return;
        if(!regions.isEmpty())regionCache.insert(index,std::move(regions));
        if(!pending || hovered<0)return;
        if(index!=hovered)switchLevel(false);
        else chooseLayer(1);
    });
}

QString Overlay::regionLabel() const
{
    if(bar || hovered<0 || drag!=Drag::None)return {};
    QString label=appLabel.isEmpty()?QString():fontMetrics().elidedText(appLabel,Qt::ElideRight,120)+"  ·  ";
    if(level)label+=QString("区域 %1/%2").arg(level).arg(layers.size()-1);
    else label+="窗口";
    if(showDimensions)label+=QString("   %1 × %2 px").arg(selected.width()).arg(selected.height());
    if(pending)return label+"    正在识别…";
    if(emptyHint)return label+"    未找到更小区域，可拖动框选";
    if(!level)return label+"    Tab 选区域";
    return label+(level+1==layers.size()?"    Tab 回到窗口":"    Tab 下一级")+"  ·  Shift+Tab 返回";
}

bool Overlay::event(QEvent *e)
{
    if(e->type()==QEvent::KeyPress || e->type()==QEvent::KeyRelease){
        auto *key=static_cast<QKeyEvent*>(e);
        if(!bar && !windows.isEmpty() && e->type()==QEvent::KeyPress &&
           (key->key()==Qt::Key_Tab || key->key()==Qt::Key_Backtab) &&
           !(key->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier))){
            if(!key->isAutoRepeat())switchLevel(key->key()==Qt::Key_Backtab || key->modifiers().testFlag(Qt::ShiftModifier));
            return true;
        }
        if(key->key()==Qt::Key_Alt && (drag==Drag::Initial || drag==Drag::Resize)){
            altHeld=e->type()==QEvent::KeyPress;
            dragTo(dragPointer);
            return true;
        }
    }
    return QDialog::event(e);
}

// QRect's right/bottom are inclusive. Adjacent regions share the *boundary*
// just after the last pixel. Never let snapping collapse a narrow selection.
QRect Overlay::alignedBox(QRect raw,Qt::Edges edges)
{
    auto old=snapped;
    snapped={};
    auto result=raw;
    if(snapEdges && !altHeld && !raw.isEmpty()){
        auto nearest=[&](int edge,int start,int end,bool vertical){
            int value=edge;
            int distance=qRound(5*devicePixelRatioF())+1;
            for(const auto &window:windows){
                auto box=window.bounds;
                if(!vertical)box=QRect(box.y(),box.x(),box.height(),box.width());
                if(box.bottom()<start || box.top()>end)continue;
                for(int x:{box.left(),box.right()+1}){
                    int delta=qAbs(x-edge);
                    if(delta<distance){value=x;distance=delta;}
                }
                // Edges of windows fully covered by this one are not visible.
                if(box.top()<=start && box.bottom()>=end && edge>=box.left() && edge<=box.right()+1)
                    break;
            }
            return value;
        };
        if(edges.testFlag(Qt::LeftEdge))result.setLeft(nearest(raw.left(),raw.top(),raw.bottom(),true));
        if(edges.testFlag(Qt::RightEdge))result.setRight(nearest(raw.right()+1,raw.top(),raw.bottom(),true)-1);
        if(edges.testFlag(Qt::TopEdge))result.setTop(nearest(raw.top(),raw.left(),raw.right(),false));
        if(edges.testFlag(Qt::BottomEdge))result.setBottom(nearest(raw.bottom()+1,raw.left(),raw.right(),false)-1);
        if(result.width()<=0){result.setLeft(raw.left());result.setRight(raw.right());}
        if(result.height()<=0){result.setTop(raw.top());result.setBottom(raw.bottom());}
        if(result.left()!=raw.left())snapped|=Qt::LeftEdge;
        if(result.right()!=raw.right())snapped|=Qt::RightEdge;
        if(result.top()!=raw.top())snapped|=Qt::TopEdge;
        if(result.bottom()!=raw.bottom())snapped|=Qt::BottomEdge;
    }
    if(old!=snapped)update();
    return result;
}
