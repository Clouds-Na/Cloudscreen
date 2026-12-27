#include "Editor.h"

namespace {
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
    if (tool == Tool::Move || a==b) return false;
    return tool==Tool::Arrow || tool==Tool::Line || (a.x()!=b.x() && a.y()!=b.y());
}

void Mark::draw(QPainter &p) const
{
    if (!valid()) return;
    p.setPen(QPen(color,width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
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

void Editor::paint(QPainter &p) const
{
    p.setRenderHint(QPainter::Antialiasing);
    for (const Mark &mark:marks) mark.draw(p);
}

QImage Editor::render(const QImage &frame) const
{
    if (crop.isEmpty() || !frame.rect().contains(crop)) return {};
    auto out = frame.copy(crop);
    if (out.isNull() || marks.isEmpty()) return out;
    QPainter p(&out);
    p.translate(-crop.topLeft());
    paint(p);
    p.end();
    return out;
}
