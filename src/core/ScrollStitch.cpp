#include "ScrollStitch.h"
#include <QPainter>
#include <cstring>
#include <emmintrin.h>
#include <array>
#include <algorithm>
#include <optional>
#include <utility>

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
    // Both directions compete in one vote. Positive means farther down.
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
    return high>=14 && high>=runner*3 ? best:0;
}

// Search suffix/prefix overlaps before trying approximate registration.
// A short overlap can be reliable if every pixel matches and it is unique.
int exactShift(const QImage &a,const QImage &b)
{
    const int h=a.height(),w=a.width();
    int found=0;
    const int bytes=w*4;
    const int minimum=qMax(24,h/20);
    int anchor=-1;
    for(int y=1;y<h-minimum/2;++y){
        if(std::memcmp(b.constScanLine(y),b.constScanLine(y-1),bytes)){
            anchor=y;break;
        }
    }
    if(anchor<0)return 0;
    for(int d=1;d<=h-minimum && d+anchor<h;++d){
        if(std::memcmp(a.constScanLine(d+anchor),b.constScanLine(anchor),bytes) ||
           std::memcmp(a.constScanLine(d+anchor-1),b.constScanLine(anchor-1),bytes) ||
           std::memcmp(a.constScanLine(d),b.constBits(),qsizetype(h-d)*bytes))continue;
        int changes=0;
        for(int y=anchor;y<h-d && changes<6;++y)
            changes+=std::memcmp(b.constScanLine(y),b.constScanLine(y-1),bytes)!=0;
        if(changes<6)continue;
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
    if(details>=20 && matched*100>=details*75)return true;
    // If there is only whitespace in the center, verify the votes at
    // the edges too. Ignore a floating control in a different column.
    if(details>120)return false;
    for(int band=0;band<4;++band){
        int equal=0,count=0;
        for(int y=span/8;y<span;++y){
            auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y+delta));
            auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
            for(int x=band*a.width()/4+3;x<(band+1)*a.width()/4;x+=3){
                if(qAbs(qGray(u[x])-qGray(u[x-3]))<40)continue;
                ++count;
                equal+=u[x]==v[x];
            }
        }
        if(count>75 && equal*100>count*97)return true;
    }
    return false;
}

// Horizontal contrast in 64 columns preserves letter positions, tables,
// and image edges. Vertical smoothing tolerates fractional browser redraws.
struct Row {
    alignas(16) unsigned char bins[64]{};
    int weight=0;
};
QVector<Row> describeRows(const QImage &im)
{
    const int h=im.height(),w=im.width();
    QVector<Row> rows(h);
    std::array<int,65> cuts;
    for(int x=0;x<=64;++x)cuts[x]=x*w/64;
    for(int y=0;y<h;++y){
        auto pixels=reinterpret_cast<const QRgb*>(im.constScanLine(y));
        auto &r=rows[y];
        for(int i=0;i<64;++i){
            int lo=255,hi=0,energy=0;
            int prev=qGray(pixels[cuts[i]]);
            for(int x=cuts[i];x<cuts[i+1];x+=2){
                int v=qGray(pixels[x]);
                lo=qMin(lo,v);hi=qMax(hi,v);
                energy+=qAbs(v-prev);
                prev=v;
            }
            r.bins[i]=qBound(0,(hi-lo)/2+energy/6-6,255);
        }
    }
    Row prev=rows.front();
    for(int y=0;y<h;++y){
        Row current=rows[y];
        auto &r=rows[y];
        auto &next=rows[qMin(y+1,h-1)];
        for(int x=0;x<64;++x){
            r.bins[x]=(prev.bins[x]+2*current.bins[x]+next.bins[x])/4;
            r.weight+=r.bins[x];
        }
        prev=current;
    }
    return rows;
}

// SSE2 is part of the Windows x64 baseline.
inline int distance(const Row &a,const Row &b)
{
    __m128i sum=_mm_setzero_si128();
    for(int i=0;i<64;i+=16){
        auto u=_mm_load_si128(reinterpret_cast<const __m128i*>(a.bins+i));
        auto v=_mm_load_si128(reinterpret_cast<const __m128i*>(b.bins+i));
        sum=_mm_add_epi64(sum,_mm_sad_epu8(u,v));
    }
    return _mm_cvtsi128_si32(sum)+_mm_cvtsi128_si32(_mm_srli_si128(sum,8));
}

// Verify a candidate using the actual glyphs, including the parts near
// the viewport edges that are useful when the center is mostly whitespace.
int refine(const QImage &a,const QImage &b,int d,int margin)
{
    const int h=a.height(),span=h-d;
    double cost[5]={};
    int votes=0;
    for(int y=qMax(span/8,margin);y<span-qMax(4,margin);y+=2){
        auto v=(const QRgb*)b.constScanLine(y);
        auto u=(const QRgb*)a.constScanLine(y+d);
        for(int x=3;x<a.width();x+=5){
            if(qAbs(qGray(u[x])-qGray(u[x-3]))<18 && qAbs(qGray(v[x])-qGray(v[x-3]))<18)continue;
            ++votes;
            for(int k=-2;k<=2;++k){
                int diff=qGray(v[x])-qGray(((const QRgb*)a.constScanLine(y+d+k))[x]);
                cost[k+2]+=qMin(120,qAbs(diff));
            }
        }
    }
    int best=2;
    for(int k=0;k<5;k++)if(cost[k]<cost[best])best=k;
    if(votes<25 || cost[best]>votes*44 || best==0 || best==4)return 0;
    return qMax(0,d+best-2);
}

std::optional<int> tolerantShift(const QImage &a,const QImage &b)
{
    const int h=a.height();
    const auto first=describeRows(a),second=describeRows(b);
    const int limit=h-qMax(48,h/10);
    if(limit<=0)return std::nullopt;
    QVector<double> scores(limit*2+1);
    int best=0;
    double top=0,wideTop=0;
    QVector<double> wideScores(limit*2+1);
    int wideBest=0;
    for(int d=-limit;d<=limit;++d){
        int span=h-qAbs(d);
        int error=0,total=0,lines=0;
        int innerError=0,innerTotal=0,innerLines=0;
        int trim=qMin(h/12,span/4);
        const int step=qMax(1,span/128);
        for(int y=span/7;y<span-2;y+=step){
            const Row &u=first[y+qMax(0,d)],&v=second[y+qMax(0,-d)];
            if(u.weight+v.weight<100)continue;
            const int diff=distance(u,v);
            const int detail=u.weight>100 && v.weight>100;
            error+=diff;
            total+=u.weight+v.weight;
            lines+=detail;
            if(y>=trim && y<span-trim){
                innerError+=diff;
                innerTotal+=u.weight+v.weight;
                innerLines+=detail;
            }
        }
        if(total<7500 || lines<6)continue;
        double s=1.-double(error)/total;
        wideScores[limit+d]=s;
        if(s>wideTop){wideBest=d;wideTop=s;}
        // Strong matches away from a sticky footer get a second vote.
        if(innerTotal>=9500 && innerLines>=8)
            s=qMax(s,.98-double(innerError)/innerTotal);
        scores[limit+d]=s;
        if(s>top){best=d;top=s;}
    }
    auto verify=[&](int shift,double confidence,const QVector<double> &candidates,int margin)->std::optional<int>{
        if(shift==0 && confidence>.91)return 0;
        const double required=qAbs(shift)>h*.85 ? .94 : .78;
        if(!shift || confidence<required)return std::nullopt;
        for(int d=-limit;d<=limit;++d)
            if(qAbs(shift-d)>2 && confidence-candidates[limit+d]<.024)return std::nullopt;
        const int offset=shift>0?refine(a,b,shift,margin):-refine(b,a,-shift,margin);
        if(!offset)return std::nullopt;
        return offset;
    };
    auto checked=verify(wideBest,wideTop,wideScores,0);
    if(checked)return checked;
    return verify(best,top,scores,qMin(h/12,(h-qAbs(best))/4));
}

bool conflictingInk(const QImage &before,const QImage &after,int d,bool masked=false);

// A fixed floating button can dominate a short overlap. Remove stable edge
// columns from temporary registration images only. Check the exposed text
// before accepting a displacement, even on a page full of similar lines.
std::optional<int> behindControls(const QImage &a,const QImage &b,std::optional<int> proposed)
{
    const int w=a.width(),h=a.height();
    if(h<120 || w<128 || (proposed && qAbs(*proposed)<h/8))return proposed;
    auto unchanged=[&](int y){return !std::memcmp(a.constScanLine(y),b.constScanLine(y),w*4);};
    int first=0,end=h;
    while(first<h/8 && unchanged(first))++first;
    while(h-end<h/8 && unchanged(end-1))--end;
    if(first+h-end<h/24)return proposed;
    auto valid=[&](int d){
        if(qAbs(d)>h-24)return false;
        return d>0?!conflictingInk(a,b,d,true):!conflictingInk(b,a,-d,true);
    };
    if(proposed && valid(*proposed))return proposed;

    QVector<int> edges(w);
    for(int y=first;y<end;++y){
        const auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y));
        const auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
        for(int x=2;x<w;++x)
            if(u[x]==v[x] && u[x-2]==v[x-2] && qAbs(qGray(u[x])-qGray(u[x-2]))>40)
                ++edges[x];
    }
    QList<QPair<int,int>> kept;
    int start=0,removed=0;
    const int radius=qBound(8,h/24,36);
    for(int x=0;x<w;++x){
        if(edges[x]<3)continue;
        if(x-radius>start)kept.append({start,x-radius-start});
        const int stop=qMin(w,x+radius+1);
        removed+=stop-qMax(start,x-radius);
        start=stop;
    }
    if(!removed || removed>w/4)return std::nullopt;
    if(start<w)kept.append({start,w-start});
    auto compact=[&](const QImage &src){
        QImage out(w-removed,end-first,QImage::Format_RGB32);
        if(out.isNull())return out;
        for(int y=first;y<end;++y){
            auto dst=out.scanLine(y-first);
            for(const auto &part:std::as_const(kept)){
                std::memcpy(dst,src.constScanLine(y)+4*part.first,4*part.second);
                dst+=4*part.second;
            }
        }
        return out;
    };
    auto left=compact(a),right=compact(b);
    if(left.isNull() || right.isNull())return std::nullopt;
    auto offset=tolerantShift(left,right);
    if(!offset || !*offset || !valid(*offset))return std::nullopt;
    return offset;
}

// Code and tables often differ only by line numbers. If most text was
// rendered identically, a few substituted digits can disprove a match.
// Check the whole overlap, including edges missed by the tolerant matcher.
bool substitutedText(const QImage &a,const QImage &b,int d)
{
    const int span=a.height()-d,w=a.width();
    int same=0,detail=0,changed=0,strong=0,positive=0,negative=0;
    // A sticky header can change a few digits (e.g. the time) and a
    // floating button may cover text near the opposite edge.
    auto fixedBar=[&](int start){
        int stable=0,edges=0,identical=0;
        for(int y=start;y<start+a.height()/18;++y){
            auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y));
            auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
            identical+=!std::memcmp(u,v,w*4);
            for(int x=2;x<w;x+=2){
                if(qAbs(qGray(u[x])-qGray(u[x-2]))<28 && qAbs(qGray(v[x])-qGray(v[x-2]))<28)continue;
                ++edges;
                stable+=u[x]==v[x] && u[x-2]==v[x-2];
            }
        }
        return (stable>60 && stable*3>edges) || identical>=a.height()/24;
    };
    const bool overlay=fixedBar(0) || fixedBar(a.height()-a.height()/18);
    const int inset=overlay?qMin(span/3,a.height()/6):0;
    for(int y=inset;y<span-inset;++y){
        const auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y+d));
        const auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
        const auto stationaryU=reinterpret_cast<const QRgb*>(b.constScanLine(y+d));
        const auto stationaryV=reinterpret_cast<const QRgb*>(a.constScanLine(y));
        if(!std::memcmp(u,stationaryU,w*4) || !std::memcmp(v,stationaryV,w*4))continue;
        for(int x=2;x<w;++x){
            if(qAbs(qGray(u[x])-qGray(u[x-2]))<28 && qAbs(qGray(v[x])-qGray(v[x-2]))<28)continue;
            ++detail;
            if(u[x]==v[x]){++same;continue;}
            ++changed;
            const int diff=qGray(u[x])-qGray(v[x]);
            if(qAbs(diff)<=55)continue;
            if((u[x]==stationaryU[x] && u[x-2]==stationaryU[x-2] && qAbs(qGray(u[x])-qGray(u[x-2]))>=28) ||
               (v[x]==stationaryV[x] && v[x-2]==stationaryV[x-2] && qAbs(qGray(v[x])-qGray(v[x-2]))>=28))continue;
            ++strong;
            if(diff>0)++positive;
            else ++negative;
        }
    }
    return (same*2>detail || (span<a.height()/4 && !overlay)) &&
           strong*3>changed && strong>=14 &&
           ((span<a.height()/4 && strong>120) || qMin(positive,negative)>=3);
}

// Allow vertical interpolation but not new ink in an otherwise matching row.
bool conflictingInk(const QImage &before,const QImage &after,int d,bool masked)
{
    const int span=before.height()-d,stride=before.bytesPerLine()/4;
    const int margin=masked?1:qMax(1,span/5);
    int errors=0;
    auto outside=[stride](int value,const QRgb *p){
        int lo=qMin(qGray(p[-stride]),qGray(p[stride]));
        int hi=qMax(qGray(p[-stride]),qGray(p[stride]));
        return value<qMin(lo,qGray(*p))-74 || value>qMax(hi,qGray(*p))+74;
    };
    // Detect fixed overlays in screen coordinates. Mark only persistent
    // edges and colored controls; blank text backgrounds do not count.
    const int width=before.width(),h=before.height();
    QVector<int> fixed(h);
    struct Column {int first=-1,count=0;};
    QVector<Column> conflicts(masked?width:0);
    for(int y=0;y<h;++y){
        auto u=reinterpret_cast<const QRgb*>(before.constScanLine(y));
        auto v=reinterpret_cast<const QRgb*>(after.constScanLine(y));
        fixed[y]=!std::memcmp(u,v,width*4);
    }
    auto anchored=[stride,width,h,masked](const QRgb *u,const QRgb *v,int x,int y){
        int evidence=0;
        // A flat colored status badge can change shade between frames.
        auto badge=[x](const QRgb *line){
            QRgb c=line[x];
            return (line[x-2]==c || line[x+2]==c) &&
                   std::max({qRed(c),qGreen(c),qBlue(c)})-std::min({qRed(c),qGreen(c),qBlue(c)})>60;
        };
        if(masked && badge(u) && badge(v))return true;
        for(int j=qMax(-y,-24);j<=qMin(h-y-1,24);j+=2){
            auto p=u+j*stride,q=v+j*stride;
            for(int i=qMax(2,x-24);i<qMin(width,x+25);i+=2){
                if(p[i]!=q[i] || p[i-2]!=q[i-2])continue;
                if(qAbs(qGray(p[i])-qGray(p[i-2]))>28 ||
                   (!masked && qAbs(qRed(p[i])-qBlue(p[i]))>60))
                    if(++evidence>=4)return true;
            }
        }
        return false;
    };
    for(int y=margin;y<span-margin;++y){
        if(fixed[y] || fixed[y+d] || (masked && (fixed[y-1] || fixed[y+d+1])))continue;
        auto a=reinterpret_cast<const QRgb*>(before.constScanLine(y+d));
        auto b=reinterpret_cast<const QRgb*>(after.constScanLine(y));
        auto stillA=reinterpret_cast<const QRgb*>(after.constScanLine(y+d));
        auto stillB=reinterpret_cast<const QRgb*>(before.constScanLine(y));
        for(int x=2;x<before.width()-2;++x){
            const int u=qGray(a[x]),v=qGray(b[x]);
            if(qAbs(u-v)<=48)continue;
            if(!outside(u,b+x) && !outside(v,a+x))continue;
            // Changed line numbers form a vertical trail even when the
            // repeated punctuation beside them looks screen-fixed.
            if(masked && d>h/2){
                auto &column=conflicts[x];
                if(column.first<0)column.first=y;
                if(++column.count>=8 && y-column.first>h/8)return true;
            }
            // A screen-fixed overlay may occlude a moving row on one side.
            if(anchored(a,stillA,x,y+d) || anchored(b,stillB,x,y))continue;
            if(++errors>qMax(14,span*before.width()/(masked?4000:2000)))return true;
        }
    }
    return false;
}

// Estimate sub-pixel motion on vertical gradients. Carry the fraction
// between frames rather than rounding every small movement independently.
double fractionalMotion(const QImage &a,const QImage &b,int d)
{
    int span=a.height()-d;
    double dot=0,norm=0;
    const auto stride=a.bytesPerLine()/4;
    for(int y=qMax(2,span/6);y<span-qMax(2,span/6);y+=2){
        auto u=reinterpret_cast<const QRgb*>(a.constScanLine(y+d));
        auto v=reinterpret_cast<const QRgb*>(b.constScanLine(y));
        for(int x=0;x<a.width();x+=6){
            const auto gradient=[&](const QRgb *r){
                return qGray(r[x+stride])-qGray(r[x-stride]);
            };
            int g=gradient(u)+gradient(v);
            if(qAbs(g)<100)continue;
            int diff=qGray(v[x])-qGray(u[x]);
            if(qAbs(diff)*4>qAbs(g)*3)continue;
            dot+=4.*g*diff;
            // Sharp letter edges are not linear gradients. Damp their
            // contribution when the slopes on either side disagree.
            int curvature=g-2*(qGray(u[x])+qGray(v[x])-qGray(u[x-stride])-qGray(v[x-stride]));
            norm+=double(g)*g+0.5*curvature*curvature;
        }
    }
    return norm>350000?qBound(-.55,dot/norm,.55):0.;
}

// When a floating control crosses the midpoint, prefer the middle of a
// clean run of rows. This prevents slicing the control in half.
int chooseSeam(const QImage &a,const QImage &b,int d,int low,int high)
{
    int span=a.height()-d,mid=span/2;
    int run=0,best=-1,seam=mid;
    for(int y=qMax(low,span/6);y<qMin(high+1,span-span/6);++y){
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
    return qBound(low,seam,high);
}

// Keep the two images in page order for glyph verification and sub-pixel
// refinement. A stationary redraw is distinct from an unrecognized frame.
std::optional<double> motion(const QImage &a,const QImage &b,Profile &prev,Profile &next,
                             bool *approximate=nullptr)
{
    if(a==b)return 0;
    const int down=exactShift(a,b),up=exactShift(b,a);
    if(down && up)return std::nullopt;
    if(down || up)return down-up;
    if(approximate)*approximate=true;
    if(prev.isEmpty())prev=describe(a);
    if(next.isEmpty())next=describe(b);
    int d=displacement(prev,next,a.height());
    if(!d || !(d>0?aligned(a,b,d):aligned(b,a,-d))){
        auto estimate=tolerantShift(a,b);
        if(!estimate || *estimate)estimate=behindControls(a,b,estimate);
        if(!estimate || !*estimate)return estimate;
        d=*estimate;
    }
    const auto &upper=d>0?a:b;
    const auto &lower=d>0?b:a;
    if(substitutedText(upper,lower,qAbs(d)) ||
       (qAbs(d)>a.height()*7/10 && conflictingInk(upper,lower,qAbs(d))))return std::nullopt;
    const double fraction=fractionalMotion(upper,lower,qAbs(d));
    return d+(d>0?fraction:-fraction);
}
}

// A fling can cross a whole viewport without losing any *new* content.
// When consecutive registration is uncertain, match a unique central
// region against the assembled strips, without copying the entire long image.
std::optional<double> ScrollStitch::relocate(const QImage &frame,bool checkEnds) const
{
    const int h=frame.height(),bytes=frame.bytesPerLine();
    const int inset=h/6;
    int changes=0,anchor=-1;
    for(int y=inset+1;y<h-inset;++y){
        if(!std::memcmp(frame.constScanLine(y-1),frame.constScanLine(y),bytes))continue;
        if(++changes==6){anchor=y;break;}
    }
    if(anchor<0)return std::nullopt;
    QVector<const uchar*> rows;
    rows.reserve(size().height());
    visitSlices([&](const QImage &part,int start,int count){
        for(int i=0;i<count;++i)rows.append(part.constScanLine(start+i));
    });
    std::optional<double> match;
    int candidates=0;
    for(int offset=0;offset<=rows.size()-h;++offset){
        auto equal=[&](int y){return !std::memcmp(rows[offset+y],frame.constScanLine(y),bytes);};
        if(!equal(anchor) || !equal(anchor-1) || !equal(h/2) || !equal(h-inset-1))continue;
        if(++candidates>64)return std::nullopt;
        int y=inset;
        while(y<h-inset && equal(y))++y;
        if(y<h-inset)continue;
        if(match)return std::nullopt;
        match=top.y()+offset;
    }
    if(match || !checkEnds)return match;
    // A leap across the whole captured area can also land just beyond
    // either end. Never bridge a gap in previously unseen content.
    int up=exactShift(frame,top.frame),down=exactShift(bottom.frame,frame);
    if(up && !down)return top.position-up;
    if(down && !up)return bottom.position+down;
    return std::nullopt;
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
        last=frame;
        top=bottom={frame,0,frame.height()/2};
        return Added;
    }
    if(frame.size()!=last.size())return Mismatch;
    Profile next;
    bool approximate=false;
    auto shift=motion(last,frame,profile,next,&approximate);
    // A repeated paragraph may look like a short approximate step. A
    // unique pixel-for-pixel return to a known viewport takes precedence.
    if(!strips.isEmpty() && (!shift || (approximate && size().height()>=2*frame.height()))){
        if(auto known=relocate(frame,!shift))shift=*known-cursor;
    }
    if(!shift)return Mismatch;
    if(!*shift)return Unchanged;
    double position=cursor+*shift;
    const bool above=*shift<0;
    auto &edge=above?top:bottom;
    const int sign=above?-1:1;
    // On crossing a previous boundary, register directly to that boundary.
    // Do not accumulate drift over an arbitrarily long return journey.
    if(last.cacheKey()!=edge.frame.cacheKey() && sign*(position-edge.position)>=-2){
        Profile temp;
        auto offset=motion(edge.frame,frame,temp,next);
        if(offset){
            if(qAbs(position-edge.position-*offset)>qMax(3.,frame.height()*.01))return Mismatch;
            position=edge.position+*offset;
        }
        else if(sign*(qRound(position)-edge.y())>0)return Mismatch;
    }
    auto track=[&]{
        last=frame;
        cursor=position;
        profile=std::move(next);
    };
    const int delta=sign*(qRound(position)-edge.y());
    if(delta<=0){
        track();
        return Revisited;
    }
    const int height=size().height()+delta;
    if(qint64(height)*frame.width()>maxPixels || height>60000 || strips.size()>=999)
        return Limit;
    // Seal only a slice of the old end. In top-to-bottom page order the
    // upper frame owns everything above the seam, the lower one the rest.
    const int span=frame.height()-delta;
    if(span<=0)return Mismatch;
    int cut;
    QImage strip;
    if(above){
        const int seam=chooseSeam(frame,edge.frame,delta,0,qMin(edge.cut-1,span-1));
        strip=edge.frame.copy(0,seam,frame.width(),edge.cut-seam);
        cut=delta+seam;
    }else{
        const int seam=chooseSeam(edge.frame,frame,delta,qMax(0,edge.cut+1-delta),span-1);
        strip=edge.frame.copy(0,edge.cut,frame.width(),delta+seam-edge.cut);
        cut=seam;
    }
    if(strip.isNull())return Failed;
    history.append({edge,above});
    while(history.size()>1 && (history.size()>8 || history.size()*last.sizeInBytes()>24*1024*1024))
        history.removeFirst();
    if(above)strips.prepend(strip);
    else strips.append(strip);
    edge={frame,position,cut};
    track();
    return Added;
}

bool ScrollStitch::undo()
{
    if(!canUndo())return false;
    auto back=history.takeLast();
    if(back.above){strips.removeFirst();top=back.previous;}
    else {strips.removeLast();bottom=back.previous;}
    last=back.previous.frame;
    cursor=back.previous.position;
    profile.clear();
    return true;
}

QImage ScrollStitch::render() const
{
    if(strips.isEmpty())return top.frame;
    QImage out(size(),QImage::Format_RGB32);
    if(out.isNull())return {};
    int y=0;
    visitSlices([&](const QImage &part,int sy,int rows){
        std::memcpy(out.scanLine(y),part.constScanLine(sy),rows*out.bytesPerLine());
        y+=rows;
    });
    Q_ASSERT(y==out.height());
    return out;
}

QImage ScrollStitch::preview(QSize bounds) const
{
    if(last.isNull() || bounds.isEmpty())return {};
    auto scaled=size().scaled(bounds,Qt::KeepAspectRatio).expandedTo({1,1});
    QImage out(scaled,QImage::Format_RGB32);
    if(out.isNull())return {};
    out.fill(Qt::white);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    int y=0;
    const int height=size().height();
    visitSlices([&](const QImage &part,int sy,int rows){
        const int top=qint64(y)*scaled.height()/height;
        y+=rows;
        const int bottom=qint64(y)*scaled.height()/height;
        if(bottom<=top)return;
        const QRect target(0,top,scaled.width(),bottom-top);
        const QRect source(0,sy,part.width(),rows);
        // Bilinear sampling alone can erase entire strokes in a tall page.
        // Use area downsampling on the visible strips without joining the full image.
        if(scaled.width()*2<part.width()){
            QImage slice(part.constScanLine(sy),part.width(),source.height(),
                         part.bytesPerLine(),part.format());
            p.drawImage(target.topLeft(),slice.scaled(target.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
        }else p.drawImage(target,part,source);
    });
    return out;
}
