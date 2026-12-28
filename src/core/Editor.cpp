#include "Editor.h"

namespace {
using Slot=PinDocument::Slot;
using Step=PinDocument::Step;

// Indices refer to the complete state on their respective side of the edit.
class ObjectCommand final : public QUndoCommand {
    Editor &editor;
    void apply(const QList<Slot> &remove,const QList<Slot> &insert) {
        for(auto it=remove.crbegin();it!=remove.crend();++it) editor.marks.removeAt(it->index);
        for(const auto &entry:insert) editor.marks.insert(entry.index,entry.mark);
        editor.invalidate();
    }
public:
    Step step;
    ObjectCommand(Editor &e,Step data):editor(e),step(std::move(data)){}
    void undo() override { apply(step.after,step.before); }
    void redo() override { apply(step.before,step.after); }
};

class CropCommand final : public QUndoCommand {
    Editor &editor;
    QRect before, after;
public:
    CropCommand(Editor &e, QRect r) : editor(e), before(e.crop), after(r) {}
    void redo() override { editor.crop = after; editor.invalidate(); }
    void undo() override { editor.crop = before; editor.invalidate(); }
};
}

bool Mark::valid() const
{
    if (tool==Tool::Number) return number>0;
    if (tool==Tool::Text) return !text.trimmed().isEmpty();
    if (tool==Tool::Pen || tool==Tool::Eraser) return !points.isEmpty();
    if (tool==Tool::Mosaic && (solid || !tiles.isNull())) return true;
    if (tool == Tool::Move || a==b) return false;
    return tool==Tool::Arrow || tool==Tool::Line || (a.x()!=b.x() && a.y()!=b.y());
}

void Mark::prepareMask(const QImage &frame)
{
    const QRect box=QRect(a,b).normalized().intersected(frame.rect());
    if (solid || box.isEmpty()) return;
    const int step=qMax(1,width);
    tiles=frame.copy(box).scaled((box.width()+step-1)/step,(box.height()+step-1)/step,
                                  Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    // Do not expose the original region on conversion failure.
    if (tiles.isNull()) solid=true;
}

QFont Mark::font() const
{
    QFont f("Microsoft YaHei UI");
    f.setPixelSize(width);
    return f;
}

QRect Mark::textBounds() const
{
    const QFontMetrics metrics(font());
    int w=1;
    const auto lines=text.split('\n');
    for (const auto &line:lines) w=qMax(w,metrics.horizontalAdvance(line));
    return QRect(a,QSize(w,lines.size()*metrics.lineSpacing()));
}

static constexpr int noteFlags=Qt::AlignLeft|Qt::AlignVCenter|Qt::TextWrapAnywhere;
QRect Mark::bubble() const
{
    if(!hasNote())return {};
    const auto size=QFontMetrics(font()).boundingRect(QRect(0,0,wrapWidth,100000),noteFlags,text).size();
    return QRect(b,size+QSize(24,16));
}

void Mark::fitNote(QRect crop,bool place)
{
    wrapWidth=qBound(24,crop.width()-30,320);
    QRect box=bubble();
    if(place){
        const int gap=width+32;
        int x=a.x()+gap;
        if(x+box.width()>crop.right()+1)x=a.x()-gap-box.width();
        box.moveTopLeft({x,a.y()-box.height()/2});
        if(x<crop.left())box.moveTop(a.y()+gap+box.height()<=crop.bottom()?a.y()+gap:a.y()-gap-box.height());
    }
    b={qBound(crop.left()+2,box.x(),qMax(crop.left()+2,crop.right()-box.width()-1)),
       qBound(crop.top()+2,box.y(),qMax(crop.top()+2,crop.bottom()-box.height()-1))};
}

QRect Mark::bounds() const
{
    if(tool==Tool::Text) return textBounds();
    if(tool==Tool::Number) return QRect(a-QPoint(width,width),QSize(2*width+1,2*width+1)).united(bubble());
    if(!points.isEmpty()) return points.boundingRect();
    return QRect(a,b).normalized();
}

QRect Mark::inkBounds() const
{
    int pad=tool==Tool::Arrow?qCeil(6*penWidth()+3):tool==Tool::Mosaic?0:tool==Tool::Text?3:qCeil(penWidth()/2)+2;
    return bounds().adjusted(-pad,-pad,pad,pad);
}

void Mark::translate(QPoint delta)
{
    if(delta.isNull()) return;
    a+=delta;b+=delta;points.translate(delta);holes.translate(delta);
}

bool Mark::hit(QPoint point,int radius) const
{
    if(!ordinary() || !inkBounds().adjusted(-radius,-radius,radius,radius).contains(point)) return false;
    if(tool==Tool::Text && !holes.contains(point)) return textBounds().contains(point);
    QImage patch(2*radius+1,2*radius+1,QImage::Format_ARGB32_Premultiplied);
    patch.fill(Qt::transparent);
    QPainter painter(&patch);
    painter.translate(QPoint(radius,radius)-point);
    draw(painter);
    painter.end();
    for(int y=0;y<patch.height();++y)
        for(int x=0;x<patch.width();++x) if(qAlpha(patch.pixel(x,y)))return true;
    return false;
}

void Mark::draw(QPainter &p) const
{
    if(holes.isEmpty()) { drawInk(p); return; }
    p.save();
    QPainterPath extent;
    extent.addRect(QRectF(inkBounds()));
    p.setClipPath(extent.subtracted(holes),Qt::IntersectClip);
    drawInk(p);
    p.restore();
}

void Mark::drawInk(QPainter &p) const
{
    if (!valid()) return;
    if(tool==Tool::Number) {
        p.save();
        auto accent=color.lightness()>215?color.darker(160):color;
        if(hasNote()){
            const auto box=bubble();
            p.setPen(QPen(accent,2,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(a,box.center());
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(box),9,9);
            p.setFont(font());
            p.setPen(QColor("#162945"));
            p.drawText(box.adjusted(12,8,-12,-8),noteFlags,text);
        }
        p.setPen(Qt::NoPen);p.setBrush(color);
        p.drawEllipse(a,width,width);
        auto f=font();f.setBold(true);
        f.setPixelSize(number<100?width:width*3/4);
        p.setFont(f);
        p.setPen(color.lightness()>160?Qt::black:Qt::white);
        p.drawText(QRect(a-QPoint(width,width),QSize(2*width+1,2*width+1)),Qt::AlignCenter,QString::number(number));
        p.restore();
        return;
    }
    if (tool==Tool::Mosaic) {
        const QRect area=QRect(a,b).normalized();
        if (solid || tiles.isNull()) p.fillRect(area,QColor("#172234"));
        else {
            p.setRenderHint(QPainter::SmoothPixmapTransform,false);
            p.drawImage(area,tiles);
        }
        return;
    }
    if (tool==Tool::Text) {
        p.setFont(font());
        p.setPen(color);
        const QFontMetrics fm(font());
        auto base=a+QPoint(0,fm.ascent());
        for(const auto &line:text.split('\n')){
            p.drawText(base,line);
            base.ry()+=fm.lineSpacing();
        }
        return;
    }
    p.setPen(QPen(color,penWidth(),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    if (tool==Tool::Pen || tool==Tool::Eraser) {
        p.save();
        if (tool==Tool::Eraser) p.setCompositionMode(QPainter::CompositionMode_Clear);
        if (points.size()==1) p.drawPoint(points.first());
        else p.drawPolyline(points);
        p.restore();
        return;
    }
    QRectF box = QRectF(a,b).normalized();
    if (tool==Tool::Rect) p.drawRect(box);
    else if (tool==Tool::Ellipse) p.drawEllipse(box);
    else {
        p.drawLine(a,b);
        if (tool==Tool::Arrow) {
            QLineF arm(b,a);
            arm.setLength(qMin(arm.length()*0.45, (3.+8./width)*penWidth()));
            arm.setAngle(arm.angle()+28);
            p.drawLine(arm);
            arm.setAngle(arm.angle()-56);
            p.drawLine(arm);
        }
    }
}

PinDocument PinDocument::fromImage(const QImage &source)
{
    PinDocument result;
    if(source.isNull()) return result;
    // Normalize indexed images and discard clipboard text/metadata.
    QImage pixels(source.size(),source.hasAlphaChannel() ?
        QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
    if(pixels.isNull()) return result;
    auto input=source;
    input.setDevicePixelRatio(1);
    QPainter painter(&pixels);
    if(!painter.isActive()) return result;
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(0,0,input);
    painter.end();
    result.image=result.base=pixels;
    return result;
}

PinDocument Editor::pinDocument(const QImage &frame) const
{
    if(crop.isEmpty() || !frame.rect().contains(crop)) return {};
    PinDocument pin;
    // A draft already owns a clean, cropped base. Never retain the desktop.
    if(croppedBase && crop==frame.rect()) pin.base=frame;
    else pin.base=PinDocument::fromImage(frame.copy(crop)).base;
    if(pin.base.isNull()) return {};
    // Project each operation into the final crop. Keep only the indices of
    // excluded objects so undo/redo cannot resurrect an off-screen document.
    QList<bool> visible;
    auto mapIndex=[&](int index) {
        return int(std::count(visible.cbegin(),visible.cbegin()+index,true));
    };
    auto project=[&](Mark m) {
        QRect bounds=m.inkBounds();
        m.translate(-crop.topLeft());
        if(m.tool==Tool::Mosaic && !crop.contains(bounds)) {
            QRect clipped=bounds.intersected(crop).translated(-crop.topLeft());
            if(!m.solid) {
                QImage patch(clipped.size(),QImage::Format_ARGB32_Premultiplied);
                if(patch.isNull()) {m.solid=true;m.tiles={};}
                else {
                    patch.fill(Qt::transparent);
                    QPainter painter(&patch);
                    painter.translate(-clipped.topLeft());
                    m.draw(painter);
                    painter.end();
                    m.tiles=std::move(patch);
                }
            }
            m.a=clipped.topLeft();m.b=clipped.bottomRight();
        }
        return m;
    };
    for(int i=0;i<history.count();++i) {
        auto cmd=dynamic_cast<const ObjectCommand*>(history.command(i));
        if(!cmd) continue;
        Step step;
        for(const auto &s:cmd->step.before)
            if(visible.at(s.index)) step.before.append({mapIndex(s.index),project(s.mark)});
        for(auto it=cmd->step.before.crbegin();it!=cmd->step.before.crend();++it)
            visible.removeAt(it->index);
        for(const auto &s:cmd->step.after) {
            bool keep=crop.intersects(s.mark.inkBounds());
            if(keep) step.after.append({mapIndex(s.index),project(s.mark)});
            visible.insert(s.index,keep);
        }
        if(step.before.isEmpty() && step.after.isEmpty())continue;
        pin.steps.append(std::move(step));
        if(i<history.index()) pin.cursor=pin.steps.size();
    }
    Editor local;
    local.restore(pin);
    pin.image=local.marks.isEmpty()?pin.base:local.render(pin.base);
    return pin;
}

void Editor::restore(const PinDocument &pin)
{
    croppedBase=true;
    history.clear();
    marks.clear();
    crop=pin.base.rect();
    for(const auto &step:pin.steps) {
        for(const auto &s:step.after)nextId=qMax(nextId,s.mark.id+1);
        history.push(new ObjectCommand(*this,step));
    }
    history.setIndex(pin.cursor);
}

bool Editor::covered(QRect area) const
{
    for(const auto &m:marks)
        if(m.tool==Tool::Mosaic && QRect(m.a,m.b).normalized().intersects(area)) return true;
    return false;
}

void Editor::enablePreviewCache()
{
    if(cacheEnabled) return;
    cacheEnabled=true;
    QObject::connect(&history,&QUndoStack::indexChanged,&history,[this]{ cachedInk={}; });
}

void Editor::add(Mark mark)
{
    if(!mark.valid())return;
    if(mark.tool==Tool::Eraser) {
        QPainterPath path;
        if(mark.points.size()==1) path.addEllipse(QPointF(mark.a),mark.width/2.,mark.width/2.);
        else {
            path.addPolygon(mark.points);
            QPainterPathStroker stroke;
            stroke.setWidth(mark.width);
            stroke.setCapStyle(Qt::RoundCap);
            stroke.setJoinStyle(Qt::RoundJoin);
            path=stroke.createStroke(path);
        }
        auto next=marks;
        for(auto &m:next) if(m.ordinary() && path.intersects(QRectF(m.inkBounds())))
            m.holes=m.holes.united(path);
        change(next);
        return;
    }
    mark.id=nextId++;
    Step step;
    step.after.append({int(marks.size()),mark});
    history.push(new ObjectCommand(*this,std::move(step)));
}

int Editor::nextNumber() const
{
    int n=1;
    for(const auto &m:marks)n=qMax(n,m.number+1);
    return n;
}

int Editor::hit(QPoint pos,int radius) const
{
    if(!crop.contains(pos)||covered(QRect(pos,QSize(1,1))))return -1;
    for(int i=marks.size()-1;i>=0;--i)
        if(marks[i].hit(pos,radius))return i;
    return -1;
}

void Editor::change(QList<Mark> next)
{
    Step step;
    for(int i=0;i<qMax(marks.size(),next.size());++i) {
        if(i<next.size() && !next[i].id) next[i].id=nextId++;
        if(i<marks.size() && i<next.size()) {
            const auto &a=marks.at(i),&b=next.at(i);
            if(a.id==b.id && a.a==b.a && a.b==b.b && a.width==b.width &&
               a.color==b.color && a.text==b.text && a.points==b.points && a.holes==b.holes &&
               a.strokePixels==b.strokePixels && a.wrapWidth==b.wrapWidth && a.number==b.number)continue;
        }
        if(i<marks.size())step.before.append({i,marks.at(i)});
        if(i<next.size())step.after.append({i,next.at(i)});
    }
    if(!step.before.isEmpty()||!step.after.isEmpty())
        history.push(new ObjectCommand(*this,std::move(step)));
}

void Editor::adjust(QRect next)
{
    if (!next.isEmpty() && next!=crop) history.push(new CropCommand(*this,next));
}

void Editor::replaceText(int i,const Mark &mark)
{
    if (i<0 || i>=marks.size() || marks[i].tool!=Tool::Text || mark.tool!=Tool::Text) return;
    auto next=marks;
    next[i].translate(mark.a-next[i].a);
    next[i].text=mark.text;
    next[i].width=mark.width;
    next[i].color=mark.color;
    change(next);
}

int Editor::textAt(QPoint pos) const
{
    for(int i=marks.size()-1;i>=0;--i)
        if (marks[i].tool==Tool::Text && marks[i].valid() && marks[i].textBounds().contains(pos)) return i;
    return -1;
}

QImage Editor::layer(QRect region,const Mark *preview,int hidden,bool masksOnly) const
{
    if (region.isEmpty() || (marks.isEmpty() && !preview)) return {};
    // Cache only ordinary ink. Erasure and both mask passes keep their order.
    const bool cache=cacheEnabled && !masksOnly && hidden<0 && crop.topLeft().isNull() && crop.contains(region)
        && qint64(crop.width())*crop.height()<=16*1024*1024;
    if(cache && cachedInk.isNull()) {
        cachedInk=QImage(crop.size(),QImage::Format_ARGB32_Premultiplied);
        if(!cachedInk.isNull()) {
            cachedInk.fill(Qt::transparent);
            QPainter ink(&cachedInk);
            ink.setRenderHint(QPainter::Antialiasing);
            for(const auto &m:marks) if(m.tool!=Tool::Mosaic) m.draw(ink);
        }
    }
    const bool useCache=cache && !cachedInk.isNull();
    auto overlay=useCache ? cachedInk.copy(region) :
        QImage(region.size(),QImage::Format_ARGB32_Premultiplied);
    if (overlay.isNull()) return {};
    if(!useCache) overlay.fill(Qt::transparent);
    QPainter p(&overlay);
    p.translate(-region.topLeft());
    p.setRenderHint(QPainter::Antialiasing);
    if(!useCache && !masksOnly) {
        for (int i=0;i<marks.size();++i)
            if (i!=hidden && marks[i].tool!=Tool::Mosaic) marks[i].draw(p);
    }
    if (!masksOnly && preview && preview->tool!=Tool::Mosaic) preview->draw(p);
    // Erasing works only on annotations. A later mosaic cannot reveal a solid cover.
    for (bool solid : {false,true}) {
        for (const auto &mark:marks)
            if (mark.tool==Tool::Mosaic && mark.solid==solid) mark.draw(p);
        if (preview && preview->tool==Tool::Mosaic && preview->solid==solid) preview->draw(p);
    }
    p.end();
    return overlay;
}

QImage Editor::render(const QImage &frame) const
{
    if (crop.isEmpty() || !frame.rect().contains(crop)) return {};
    auto out = frame.copy(crop);
    if (out.isNull() || marks.isEmpty()) return out;
    auto ink=layer(crop);
    if (ink.isNull()) return {};
    QPainter p(&out);
    p.drawImage(0,0,ink);
    p.end();
    return out;
}
