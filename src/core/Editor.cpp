#include "Editor.h"

namespace {
class TextCommand final : public QUndoCommand {
    Editor &editor;
    int index;
    Mark before, after;
public:
    TextCommand(Editor &e,int i,const Mark &m):editor(e),index(i),before(e.marks[i]),after(m){}
    void redo() override { editor.marks[index]=after; }
    void undo() override { editor.marks[index]=before; }
};

class DrawCommand final : public QUndoCommand {
    Editor &editor;
    Mark mark;
public:
    DrawCommand(Editor &e, const Mark &m) : editor(e), mark(m) {}
    void redo() override { editor.marks.append(mark); }
    void undo() override { editor.marks.removeLast(); }
};

class CropCommand final : public QUndoCommand {
    Editor &editor;
    QRect before, after;
public:
    CropCommand(Editor &e, QRect r) : editor(e), before(e.crop), after(r) {}
    void redo() override { editor.crop = after; }
    void undo() override { editor.crop = before; }
};
}

bool Mark::valid() const
{
    if (tool==Tool::Text) return !text.trimmed().isEmpty();
    if (tool==Tool::Pen || tool==Tool::Eraser) return !points.isEmpty();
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

void Mark::draw(QPainter &p) const
{
    if (!valid()) return;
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
    p.setPen(QPen(color,width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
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
            arm.setLength(qMin(arm.length()*0.45, 8.0+3*width));
            arm.setAngle(arm.angle()+28);
            p.drawLine(arm);
            arm.setAngle(arm.angle()-56);
            p.drawLine(arm);
        }
    }
}

void Editor::add(Mark mark)
{
    if (mark.valid()) history.push(new DrawCommand(*this,mark));
}

void Editor::adjust(QRect next)
{
    if (!next.isEmpty() && next!=crop) history.push(new CropCommand(*this,next));
}

void Editor::replaceText(int i,const Mark &mark)
{
    if (i<0 || i>=marks.size() || marks[i].tool!=Tool::Text || mark.tool!=Tool::Text) return;
    const auto &old=marks[i];
    if (mark.a!=old.a || mark.text!=old.text || mark.width!=old.width || mark.color!=old.color)
        history.push(new TextCommand(*this,i,mark));
}

int Editor::textAt(QPoint pos) const
{
    for(int i=marks.size()-1;i>=0;--i)
        if (marks[i].tool==Tool::Text && marks[i].valid() && marks[i].textBounds().contains(pos)) return i;
    return -1;
}

QImage Editor::layer(QRect region,const Mark *preview,int hidden) const
{
    if (region.isEmpty() || (marks.isEmpty() && !preview)) return {};
    QImage overlay(region.size(),QImage::Format_ARGB32_Premultiplied);
    if (overlay.isNull()) return {};
    overlay.fill(Qt::transparent);
    QPainter p(&overlay);
    p.translate(-region.topLeft());
    p.setRenderHint(QPainter::Antialiasing);
    for (int i=0;i<marks.size();++i)
        if (i!=hidden && marks[i].tool!=Tool::Mosaic) marks[i].draw(p);
    if (preview && preview->tool!=Tool::Mosaic) preview->draw(p);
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
