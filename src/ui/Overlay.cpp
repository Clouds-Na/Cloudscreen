#include "Overlay.h"
#include "EditorBar.h"
#include "../core/Selection.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QShortcut>

Overlay::Overlay(QImage image, bool quick)
    : QDialog(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
      frame(std::move(image)), quick(quick)
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::CrossCursor);
    QFont labelFont("Microsoft YaHei UI");
    labelFont.setPixelSize(14);
    setFont(labelFont);
    setWindowTitle("C_Screen · 框选");
}

QRectF Overlay::displayBox() const
{
    return QRectF(selected.x() * qreal(width()) / frame.width(),
                  selected.y() * qreal(height()) / frame.height(),
                  selected.width() * qreal(width()) / frame.width(),
                  selected.height() * qreal(height()) / frame.height());
}

QRect Overlay::badge(const QRectF &box, QString *text) const
{
    QString label = box.isEmpty() ? (quick ? QStringLiteral("拖动框选    ·    松开复制    ·    Esc 取消")
                                          : QStringLiteral("拖动框选    ·    松开编辑    ·    Esc 取消"))
        : QString("%1 × %2 px").arg(selected.width()).arg(selected.height());
    if (failed) label="复制失败，请按 Ctrl+C 重试";
    if (text) *text = label;
    int w = fontMetrics().horizontalAdvance(label) + 32;
    int x = box.isEmpty() ? (width()-w)/2 : qBound(0, int(box.left()), qMax(0,width()-w));
    int y = box.isEmpty() ? 28 : int(box.top())-43;
    if (y < 0) y = qMin(height()-36, int(box.bottom())+8);
    return QRect(x,y,w,34);
}

void Overlay::changeSelection(const QRect &next)
{
    if (next == selected) return;
    const auto oldBox = displayBox();
    const auto oldBadge = badge(oldBox);
    selected = next;
    if (bar) { update(); return; }
    const auto newBox = displayBox();
    // Pixels outside both boxes and well inside their intersection are unchanged.
    // Leave a margin for the outline and fractional DPI rounding.
    auto before = oldBox.toAlignedRect();
    auto after = newBox.toAlignedRect();
    auto dirty = QRegion(before.adjusted(-2,-2,2,2)) | after.adjusted(-2,-2,2,2);
    dirty -= before.intersected(after).adjusted(2,2,-2,-2);
    update(dirty | oldBadge.adjusted(-2,-2,2,2) | badge(newBox).adjusted(-2,-2,2,2));
}

static QPointF grip(QRectF box, int x, int y)
{
    return box.center()+QPointF(x*box.width()/2,y*box.height()/2);
}

void Overlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.drawImage(rect(), frame);
    const auto box = displayBox();
    if (bar) {
        p.save();
        p.setClipRect(box);
        p.scale(qreal(width())/frame.width(),qreal(height())/frame.height());
        doc.paint(p);
        if (preview) preview->draw(p);
        p.restore();
    }
    QPainterPath shade;
    shade.addRect(QRectF(rect()));
    if (!box.isEmpty()) shade.addRect(box);
    p.fillPath(shade, QColor(6, 17, 35, 128));
    if (!box.isEmpty()) {
        p.setPen(QPen(QColor("#3184ff"), 2));
        p.drawRect(box);
        if (bar && bar->tool==Tool::Move) {
            p.setRenderHint(QPainter::Antialiasing);
            p.setBrush(QColor("#3184ff"));
            p.setPen(QPen(Qt::white,1.5));
            for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++)
                if (x || y) p.drawEllipse(grip(box,x,y),5,5);
        }
    }
    QString text;
    const auto pill = badge(box, &text);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(failed ? QColor("#b13527") : QColor(14, 28, 51, 238));
    p.drawRoundedRect(pill,8,8);
    p.setPen(Qt::white);
    p.drawText(pill,Qt::AlignCenter,text);
}

void Overlay::edit()
{
    doc.crop=selected;
    bar=new EditorBar(doc.history,this);
    connect(bar,&EditorBar::cancelRequested,this,&QDialog::reject);
    connect(bar,&EditorBar::copyRequested,this,&Overlay::copyNow);
    connect(bar,&EditorBar::toolChanged,this,&Overlay::sync);
    connect(&doc.history,&QUndoStack::indexChanged,this,&Overlay::sync);
    auto *flip = new QShortcut(QKeySequence(Qt::Key_Tab),this);
    connect(flip,&QShortcut::activated,this,[this]{
        if (drag==Drag::None) {
            toolbarFlipped=!toolbarFlipped;
            sync();
        }
    });
    setMouseTracking(true);
    sync();
}

void Overlay::sync()
{
    selected=doc.crop;
    bar->place(displayBox().toAlignedRect());
    if (toolbarFlipped) {
        const int y = bar->geometry().center().y() < height()/2 ? height()-bar->height()-10 : 10;
        bar->move(bar->x(),qMax(0,y));
    }
    bar->show();
    setCursor(bar->tool==Tool::Move ? Qt::ArrowCursor : Qt::CrossCursor);
    update();
}

void Overlay::copyNow()
{
    if (writing || drag!=Drag::None || doc.crop.isEmpty()) return;
    writing=true;
    emit copyRequested();
}

void Overlay::copyFailed()
{
    writing=false;
    failed=true;
    if (!bar) edit();
    update();
}

QPoint Overlay::pixel(QPointF pos) const
{
    return {qRound(pos.x()*frame.width()/width()),qRound(pos.y()*frame.height()/height())};
}

QPoint Overlay::handleAt(QPointF pos) const
{
    const auto box=displayBox();
    QPoint result;
    qreal distance=10;
    for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x) {
        if (!x && !y) continue;
        const qreal d=QLineF(pos,grip(box,x,y)).length();
        if (d<distance) {
            result={x,y};
            distance=d;
        }
    }
    return result;
}

static QRect moved(QRect box,QPoint delta,QSize size)
{
    box.moveTo(qBound(0,box.x()+delta.x(),size.width()-box.width()),
               qBound(0,box.y()+delta.y(),size.height()-box.height()));
    return box;
}

void Overlay::dragTo(QPointF pos)
{
    const auto delta=pixel(pos)-pixel(anchor);
    auto box=doc.crop;
    switch (drag) {
    case Drag::Initial:
        changeSelection(pixelBounds(anchor,pos,size(),frame.size()));
        return;
    case Drag::Move:
        changeSelection(moved(box,delta,frame.size()));
        return;
    case Drag::Resize:
        if(handle.x()<0) box.setLeft(qBound(0,box.left()+delta.x(),box.right()));
        if(handle.x()>0) box.setRight(qBound(box.left(),box.right()+delta.x(),frame.width()-1));
        if(handle.y()<0) box.setTop(qBound(0,box.top()+delta.y(),box.bottom()));
        if(handle.y()>0) box.setBottom(qBound(box.top(),box.bottom()+delta.y(),frame.height()-1));
        changeSelection(box);
        return;
    case Drag::Draw: {
        const auto point=pixel(pos);
        preview->b={qBound(box.left(),point.x(),box.right()),qBound(box.top(),point.y(),box.bottom())};
        update(displayBox().toAlignedRect());
        return;
    }
    case Drag::None: return;
    }
}

void Overlay::abortDrag()
{
    drag=Drag::None;
    preview.reset();
    if (bar) sync();
    else reject();
}

void Overlay::mousePressEvent(QMouseEvent *e)
{
    if (writing) return;
    if (e->button()==Qt::RightButton) {
        if (!bar || drag!=Drag::None) abortDrag();
        else bar->select(Tool::Move);
        return;
    }
    if (e->button()!=Qt::LeftButton || drag!=Drag::None) return;
    anchor=e->position();
    if (!bar) {
        drag=Drag::Initial;
        changeSelection({});
        return;
    }
    if (bar->tool==Tool::Move) {
        handle=handleAt(anchor);
        if (!handle.isNull()) drag=Drag::Resize;
        else if (displayBox().contains(anchor)) drag=Drag::Move;
    } else if (doc.crop.contains(pixel(anchor))) {
        drag=Drag::Draw;
        preview=Mark{bar->tool,pixel(anchor),pixel(anchor),bar->color,bar->stroke};
    }
    if (drag!=Drag::None) {
        failed=false;
        bar->hide();
        update();
    }
}

void Overlay::mouseMoveEvent(QMouseEvent *e)
{
    if (drag!=Drag::None) { dragTo(e->position()); return; }
    if (!bar || bar->tool!=Tool::Move) return;
    auto h=handleAt(e->position());
    if (h.isNull()) setCursor(displayBox().contains(e->position()) ? Qt::SizeAllCursor : Qt::ArrowCursor);
    else if (!h.x()) setCursor(Qt::SizeVerCursor);
    else if (!h.y()) setCursor(Qt::SizeHorCursor);
    else setCursor(h.x()==h.y() ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
}

void Overlay::mouseReleaseEvent(QMouseEvent *e)
{
    if (drag==Drag::None || e->button()!=Qt::LeftButton) return;
    dragTo(e->position());
    drag=Drag::None;
    if (selected.isEmpty()) return;
    if (!bar) {
        if (quick) { doc.crop=selected; copyNow(); }
        else edit();
        return;
    }
    if (preview) {
        auto mark=*preview;
        preview.reset();
        doc.add(mark);
    } else doc.adjust(selected);
    sync();
}

void Overlay::keyPressEvent(QKeyEvent *e)
{
    if (writing) return;
    if (e->key()==Qt::Key_Escape) {
        if (drag!=Drag::None) abortDrag();
        else reject();
        return;
    }
    if (!bar || drag!=Drag::None) return;
    if (e->matches(QKeySequence::Undo)) doc.history.undo();
    else if (e->matches(QKeySequence::Redo) ||
             (e->modifiers()==Qt::ControlModifier && e->key()==Qt::Key_Y)) doc.history.redo();
    else if (e->matches(QKeySequence::Copy)) copyNow();
    else if (e->key()==Qt::Key_Space) bar->select(Tool::Move);
    else if (bar->tool==Tool::Move) {
        QPoint step;
        switch(e->key()) {
        case Qt::Key_Left: step={-1,0}; break;
        case Qt::Key_Right: step={1,0}; break;
        case Qt::Key_Up: step={0,-1}; break;
        case Qt::Key_Down: step={0,1}; break;
        default: return;
        }
        doc.adjust(moved(doc.crop,step,frame.size()));
    }
}
