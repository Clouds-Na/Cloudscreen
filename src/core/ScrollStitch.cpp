#include "ScrollStitch.h"
#include <QPainter>
#include <cstring>

namespace {
// A repetitive line cannot identify a unique position. Vote separately
// across five bands so that a blinking caret or floating button is local.
using Profile=QHash<quint64,int>;
Profile describe(const QImage &image)
{
    Profile result;
    for(int y=0;y<image.height();++y){
        auto row=reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for(int band=0;band<5;++band){
            quint64 hash=band+1;
            int lo=255,hi=0;
            for(int x=band*image.width()/5;x<(band+1)*image.width()/5;x+=3){
                int v=qGray(row[x]);
                lo=qMin(lo,v);hi=qMax(hi,v);
                hash=hash*1099511628211ULL ^ (v>>3);
            }
            if(hi-lo<40)continue;
            auto it=result.find(hash);
            if(it==result.end())result.insert(hash,y);
            else *it=-1;
        }
    }
    return result;
}

int displacement(const Profile &a,const Profile &b,int h)
{
    // Include reverse shifts in the competition so scrolling up cannot
    // accidentally win as a smaller forward shift on repeated text.
    QVector<int> votes(2*h,0);
    int best=-1,high=0,runner=0;
    for(auto it=b.cbegin();it!=b.cend();++it){
        if(it.value()<0)continue;
        int y=a.value(it.key(),-1);
        if(y<0)continue;
        int d=y-it.value();
        if(!d || qAbs(d)>h*85/100)continue;
        ++votes[h+d];
    }
    for(int i=0;i<votes.size();++i){
        if(votes[i]>high){runner=high;high=votes[i];best=i-h;}
        else runner=qMax(runner,votes[i]);
    }
    return high>=14 && high>=runner*3 && best>0 ? best:0;
}

// Smooth gradients and sparse graphics may not contain textured text.
// Only accept an unambiguous byte-for-byte suffix in this case.
int exactShift(const QImage &a,const QImage &b)
{
    int h=a.height(),w=a.width(),found=0;
    QVector<quint64> before(h),after(h);
    auto signature=[w](const uchar *data){
        auto row=reinterpret_cast<const QRgb*>(data);
        quint64 hash=1;
        for(int x=0;x<w;x+=7)hash=hash*1099511628211ULL ^ row[x];
        return hash;
    };
    for(int y=0;y<h;y++){
        before[y]=signature(a.constScanLine(y));
        after[y]=signature(b.constScanLine(y));
    }
    for(int d=1;d<=h*85/100;d++){
        if(before[d]!=after[0] || before[h-1]!=after[h-1-d])continue;
        int changes=0,y=0;
        for(;y<h-d;++y){
            if(before[y+d]!=after[y])break;
            if(y && after[y]!=after[y-1])++changes;
        }
        if(y<h-d || changes<12)continue;
        if(std::memcmp(a.constScanLine(d),b.constBits(),qsizetype(h-d)*a.bytesPerLine()))continue;
        if(found)return 0;
        found=d;
    }
    return found;
}

// Check the proposed shift across the overlap, not only where votes came
// from. Fixed bars may occupy its ends, so measure the middle separately.
bool aligned(const QImage &a,const QImage &b,int delta)
{
    int span=a.height()-delta,details=0,matched=0;
    for(int y=span/6;y<span-span/6;y+=2){
        auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y+delta));
        auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
        for(int x=3;x<a.width();x+=4){
            if(qAbs(qGray(u[x])-qGray(u[x-3]))<32 && qAbs(qGray(v[x])-qGray(v[x-3]))<32)continue;
            ++details;
            if(qAbs(qGray(u[x])-qGray(v[x]))<=18)++matched;
        }
    }
    return details>=20 && matched*100>=details*75;
}

// When a floating control crosses the midpoint, prefer the middle of a
// clean run of rows. This prevents slicing the control in half.
int chooseSeam(const QImage &a,const QImage &b,int d,int start)
{
    int span=a.height()-d,mid=span/2;
    int run=0,best=-1,seam=mid;
    for(int y=qMax(start+1-d,span/6);y<span-span/6;++y){
        auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y+d));
        auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
        int diff=0;
        for(int x=0;x<a.width() && diff<=2;x+=5)
            if(qAbs(qGray(u[x])-qGray(v[x]))>12)++diff;
        if(diff>2){run=0;continue;}
        ++run;
        int center=y-(run-1)/2;
        int score=run*2-qAbs(center-mid);
        if(score>best){best=score;seam=center;}
    }
    return qBound(qMax(0,start+1-d),seam,a.height()-d-1);
}
}

ScrollStitch::Result ScrollStitch::append(const QImage &image)
{
    if(image.isNull())return Failed;
    if(qint64(image.width())*image.height()>maxPixels || image.height()>60000)return Limit;
    auto frame=image.convertToFormat(QImage::Format_RGB32);
    if(frame.isNull())return Failed;
    if(frame.devicePixelRatio()!=1)frame.setDevicePixelRatio(1);
    if(frame.bytesPerLine()!=frame.width()*4)frame=frame.copy();
    if(frame.isNull())return Failed;
    if(last.isNull()){
        last=frame;height=frame.height();profile=describe(frame);
        return Added;
    }
    if(frame.size()!=last.size())return Mismatch;
    if(frame==last)return Unchanged;
    auto next=describe(frame);
    int delta=displacement(profile,next,frame.height());
    if(!delta || !aligned(last,frame,delta))delta=exactShift(last,frame);
    if(!delta)return Mismatch;
    if(qint64(height+delta)*frame.width()>maxPixels || height+delta>60000 || strips.size()>=999)
        return Limit;

    // Split near the middle of the overlap. Keep the live tail replaceable
    // so stationary headers and footers do not repeat at every seam.
    int seam=chooseSeam(last,frame,delta,start);
    auto strip=last.copy(0,start,frame.width(),delta+seam-start);
    if(strip.isNull())return Failed;
    history.append({last,start,height});
    while(history.size()>1 && (history.size()>8 || history.size()*last.sizeInBytes()>24*1024*1024))
        history.removeFirst();
    strips.append(strip);
    height+=delta;
    start=seam;
    last=frame;
    profile=std::move(next);
    return Added;
}

bool ScrollStitch::undo()
{
    if(!canUndo())return false;
    auto back=history.takeLast();
    strips.removeLast();
    last=back.frame;start=back.start;height=back.height;
    profile=describe(last);
    return true;
}

QImage ScrollStitch::render() const
{
    if(strips.isEmpty())return last;
    QImage out(size(),QImage::Format_RGB32);
    if(out.isNull())return {};
    int y=0;
    for(const auto &part:strips){
        std::memcpy(out.scanLine(y),part.constBits(),part.sizeInBytes());
        y+=part.height();
    }
    Q_ASSERT(y+last.height()-start==height);
    std::memcpy(out.scanLine(y),last.constScanLine(start),qsizetype(height-y)*out.bytesPerLine());
    return out;
}

QImage ScrollStitch::preview(QSize bounds) const
{
    if(last.isNull() || bounds.isEmpty())return {};
    auto scaled=size().scaled(bounds,Qt::KeepAspectRatio).expandedTo({1,1});
    QImage out(scaled,QImage::Format_RGB32);
    out.fill(Qt::white);
    QPainter p(&out);
    int y=0;
    auto draw=[&](const QImage &part,int sy){
        const int top=qint64(y)*scaled.height()/height;
        y+=part.height()-sy;
        const int bottom=qint64(y)*scaled.height()/height;
        if(bottom>top)p.drawImage(QRect(0,top,scaled.width(),bottom-top),part,
                                  QRect(0,sy,part.width(),part.height()-sy));
    };
    for(const auto &part:strips)draw(part,0);
    draw(last,start);
    return out;
}
