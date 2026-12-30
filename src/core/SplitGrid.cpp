#include "SplitGrid.h"
#include <algorithm>

bool SplitGrid::divide(int r,int c)
{
    if(r<1 || c<1 || r>pixels.height() || c>pixels.width() || qint64(r)*c>maxPieces)
        return false;
    auto edges=[](int length,int n){
        QList<int> result;
        for(int i=1;i<n;++i)result.append(int(qint64(length)*i/n));
        return result;
    };
    xs=edges(pixels.width(),c);
    ys=edges(pixels.height(),r);
    return true;
}

bool SplitGrid::insert(Qt::Orientation d,int pos)
{
    if(pos<=0 || pos>=extent(d) || count()+(d==Qt::Horizontal?columns():rows())>maxPieces)
        return false;
    auto &list=d==Qt::Horizontal?ys:xs;
    auto at=std::lower_bound(list.begin(),list.end(),pos);
    if(at!=list.end() && *at==pos)return false;
    list.insert(at,pos);
    return true;
}

bool SplitGrid::move(Qt::Orientation d,int i,int pos)
{
    auto &list=d==Qt::Horizontal?ys:xs;
    if(i<0 || i>=list.size())return false;
    list[i]=qBound(list.value(i-1,0)+1,pos,list.value(i+1,extent(d))-1);
    return true;
}

bool SplitGrid::remove(Qt::Orientation d,int i)
{
    auto &list=d==Qt::Horizontal?ys:xs;
    if(i<0 || i>=list.size())return false;
    list.removeAt(i);
    return true;
}

QRect SplitGrid::piece(int index) const
{
    if(index<0 || index>=count())return {};
    int r=index/columns(), c=index%columns();
    int left=xs.value(c-1,0),top=ys.value(r-1,0);
    return {left,top,xs.value(c,pixels.width())-left,ys.value(r,pixels.height())-top};
}
