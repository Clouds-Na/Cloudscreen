// Optional renderer regression: pass the folder containing Edge screenshots
// of scroll-page.html (806x12672, scene=0..3 with and without &film).
#include "ScrollStitch.h"
#include <QtGui>
#include <algorithm>
#include <cstdio>

static int errors=0;
static void replay(const QImage &doc,const QImage &film,int scene,int mode,int route)
{
    ScrollStitch stitch;
    int accepted=0,rejected=0,wrong=0,pos=0,maxError=0;
    QList<double> durations;
    const int count=mode==0?70:mode==1?24:22;
    QList<int> offsets,order;
    for(int i=0;i<count;++i){
        if(mode==2)pos=261*i+(37*i)%89;
        else if(i)pos+=mode==0?16+(i*47)%160:261+(i*173)%285;
        offsets<<pos;
    }
    if(route==0)for(int i=0;i<count;++i)order<<i;
    if(route==1)for(int i=count-1;i>=0;--i)order<<i;
    if(route==2){
        // Extend both ends from the middle, repeatedly crossing known content.
        int here=count/2;order<<here;
        for(int stop:{count*3/4,count/4,count-1,0,count/2,count/2-1,count/2})
            while(here!=stop){here+=stop>here?1:-1;order<<here;}
    }
    int low=offsets[order.first()],high=low;
    for(int i:order){
        pos=offsets[i];
        const bool growing=!accepted || pos<low || pos>high;
        low=qMin(low,pos);high=qMax(high,pos);
        auto tile=(mode==2?film:doc).copy(0,mode==2?i*576:pos,806,576);
        QElapsedTimer timer;timer.start();
        auto status=stitch.append(tile);
        durations<<timer.nsecsElapsed()/1e6;
        if(status!=(growing?ScrollStitch::Added:ScrollStitch::Revisited)){
            ++rejected;continue;
        }
        ++accepted;
        int err=stitch.size().height()-576-(high-low);
        maxError=qMax(maxError,qAbs(err));
        if(qAbs(err)>(mode==2?1:0)){
            if(!wrong)printf("  first bad offset step %d wanted %d got %d\n",i,high-low,high-low+err);
            ++wrong;
        }
    }
    std::sort(durations.begin(),durations.end());
    auto result=stitch.render();
    int gap=result.height()-576-(high-low);
    bool failed=wrong || rejected || (mode==2?qAbs(gap)>1:result!=doc.copy(0,low,806,576+high-low));
    printf("scene %d %s %s accept %d skip %d misplaced %d maxerr %d final %+d px p95 %.2fms %s\n",
           scene,route==0?"down":route==1?"up":"turns",mode==0?"wheel":mode==1?"fling":"mixed",accepted,rejected,wrong,maxError,gap,
           durations[durations.size()*95/100],failed?"FAIL":"ok");
    errors+=failed;
}

// Simulate a fast wheel over fixed bars and a floating control. Check both
// directions and also try unrelated areas with the very same controls.
static void occluded(const QImage &doc,int scene)
{
    int missed=0,wrong=0,gaps=0;
    for(int n=0;n<20;++n){
        int start=1400+n*417;
        int jump=377+n*13%70;
        auto page=[&](int pos,bool redraw){
            QImage image=doc.copy(0,pos,806,576);
            QPainter p(&image);
            if(redraw){
                p.setOpacity(.25);
                p.drawImage(QPoint(),doc,QRect(0,pos+1,806,576));
                p.setOpacity(1);
            }
            p.fillRect(0,0,806,24,Qt::white);
            p.fillRect(0,543,806,33,Qt::white);
            p.setBrush(Qt::white);
            p.drawEllipse(QPoint(410,497),20,20);
            p.end();
            return image;
        };
        auto a=page(start,false);
        for(bool gap:{false,true}){
            auto b=page(start+(gap?jump+576:jump),true);
            for(bool up:{false,true}){
                ScrollStitch s;
                s.append(up?b:a);
                bool added=s.append(up?a:b)==ScrollStitch::Added;
                if(!up && added && (gap || qAbs(s.size().height()-576-jump)>1))
                    printf("  bad start %d jump %d actual %d\n",start,jump+gap*576,s.size().height()-576);
                if(gap)gaps+=added;
                else if(!added)++missed;
                else if(qAbs(s.size().height()-576-jump)>1)++wrong;
            }
        }
    }
    printf("scene %d fixed controls missed %d/40 wrong %d false joins %d/40\n",scene,missed,wrong,gaps);
    // Very short overlaps can be ambiguous. Rejecting everything must
    // still fail the suite, and any wrong placement is a regression.
    errors+=wrong+gaps+(missed>20);
}

static void jumpBack(const QImage &doc,int scene)
{
    ScrollStitch stitch;
    QList<int> path;
    for(int y=2100;y<=6100;y+=200)path<<y;
    path<<3589<<4872<<2337<<1901<<1750<<5876<<6112<<6270<<1409<<1214;
    int low=path.first(),high=low;
    for(int y:path){
        bool grows=stitch.size().isEmpty() || y<low || y>high;
        low=qMin(low,y);high=qMax(high,y);
        auto result=stitch.append(doc.copy(0,y,806,576));
        if(result!=(grows?ScrollStitch::Added:ScrollStitch::Revisited) ||
           stitch.render()!=doc.copy(0,low,806,576+high-low)){
            printf("scene %d jump back to %d FAIL\n",scene,y);
            ++errors;return;
        }
    }
    printf("scene %d jump back ok\n",scene);
}

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QDir dir(argc==2?argv[1]:".");
    for(int scene=0;scene<4;++scene){
        auto read=[&](QString key){return QImage(dir.filePath(key+QString::number(scene)+".png")).convertToFormat(QImage::Format_RGB32);};
        auto doc=read("doc"),film=read("film");
        if(doc.size()!=QSize(806,12672)||film.size()!=doc.size())return 2;
        for(int m=0;m<3;m++)for(int route=0;route<3;route++)replay(doc,film,scene,m,route);
        jumpBack(doc,scene);
        occluded(doc,scene);
        // No overlap in either direction.
        int spurious=0;
        for(int i=0;i<40;++i){
            int pos=1000+211*i;
            ScrollStitch stitch;
            stitch.append(doc.copy(0,pos,806,576));
            int jump=(i%2?-1:1)*(709+i*13);
            if(stitch.append(doc.copy(0,pos+jump,806,576))==ScrollStitch::Added){
                printf("scene %d pos %d jump %d false positive %d\n",scene,pos,jump,stitch.size().height()-576);
                ++spurious;
            }
        }
        printf("scene %d false positives %d/40\n",scene,spurious);
        errors+=spurious;
    }
    return errors?1:0;
}
