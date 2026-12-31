#include "Overlay.h"
#include "EditorBar.h"
#include "../core/Selection.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QShortcut>
#include <QPlainTextEdit>
#include <QGuiApplication>
#include <QInputMethod>
#include <QPaintEvent>
#include <QToolTip>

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
    setWindowTitle("Cloudscreen · 框选");
}

void Overlay::setAssist(bool lines,bool zoom,bool copy,QList<WindowDetector::Target> bounds,
                        bool snap,WindowDetector::Query query)
{
    guides=lines;
    magnifier=zoom;
    doubleCopy=copy;
    windows=std::move(bounds);
    snapEdges=snap && !windows.isEmpty();
    lookup=std::move(query);
    for(auto &window:windows)window.bounds=window.bounds.intersected(frame.rect());
    if (guides || magnifier || !windows.isEmpty()) {
        setMouseTracking(true);
        trackPointer(mapFromGlobal(QCursor::pos()));
    }
}

QPoint Overlay::sample(QPointF pos) const
{
    auto axis=[](qreal v,int length,int pixels) {
        if (v>=length-1) return pixels-1;
        return qBound(0,qFloor(v*pixels/length),pixels-1);
    };
    return {axis(pos.x(),width(),frame.width()),axis(pos.y(),height(),frame.height())};
}

QRect Overlay::lensBox() const
{
    const auto pt=pointer.toPoint();
    const auto label=badge(displayBox());
    QRect fallback;
    for (int y:{18,-132}) for (int x:{18,-132}) {
        const QRect box(pt+QPoint(x,y),QSize(114,114));
        if (!rect().contains(box)) continue;
        if (!box.intersects(label)) return box;
        fallback=box;
    }
    return fallback;
}

QRegion Overlay::assistRegion() const
{
    QRegion dirty;
    if (guides) {
        dirty|=QRect(0,qRound(pointer.y())-2,width(),5);
        dirty|=QRect(qRound(pointer.x())-2,0,5,height());
    }
    if (magnifier) dirty|=lensBox().adjusted(-1,-1,1,1);
    return dirty;
}

void Overlay::trackPointer(QPointF pos)
{
    const auto old=assistRegion();
    pointer=pos;
    if (drag==Drag::None) hoverWindow(pos);
    else dragTo(pos);
    update(old | assistRegion());
}

void Overlay::drawAssist(QPainter &p) const
{
    p.save();
    if (guides) {
        p.setPen(QPen(QColor("#3184ff"),1,Qt::DashLine));
        p.drawLine(QPointF(0,pointer.y()),QPointF(width(),pointer.y()));
        p.drawLine(QPointF(pointer.x(),0),QPointF(pointer.x(),height()));
    }
    if (magnifier) {
        const auto box=lensBox();
        if (!box.isEmpty()) {
            const auto pos=sample(pointer);
            const QRect area(pos-QPoint(5,5),QSize(11,11));
            const auto source=area.intersected(frame.rect());
            p.fillRect(box,QColor("#162234"));
            p.setRenderHint(QPainter::SmoothPixmapTransform,false);
            const auto origin=box.topLeft()+QPoint(2,2);
            const QRect dest(origin+(source.topLeft()-area.topLeft())*10,source.size()*10);
            if(!bar)p.drawImage(dest,frame,source);
            else {
                // Never sample an unmasked desktop under an annotation.
                auto sampleImage=frame.copy(source);
                if(!doc.marks.isEmpty() || preview){
                    auto ink=doc.layer(source,preview?&*preview:nullptr,textIndex,peek);
                    if(ink.isNull()){p.restore();return;}
                    QPainter merge(&sampleImage);
                    merge.drawImage(0,0,ink);
                }
                p.drawImage(dest,sampleImage);
            }
            p.setPen(QColor(0,0,0,55));
            for(int i=1;i<11;++i) {
                p.drawLine(origin+QPoint(10*i,0),origin+QPoint(10*i,109));
                p.drawLine(origin+QPoint(0,10*i),origin+QPoint(109,10*i));
            }
            p.setPen(QPen(Qt::white,3));
            p.drawRect(QRect(origin+QPoint(50,50),QSize(10,10)));
            p.setPen(QPen(QColor("#1677ff"),1));
            p.drawRect(QRect(origin+QPoint(50,50),QSize(10,10)));
        }
    }
    p.restore();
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
    if (!error.isEmpty()) label=fontMetrics().elidedText(error,Qt::ElideRight,qMax(1,width()-40));
    else if (writing) label="正在处理图片…";
    else if(!bar && hovered>=0 && drag==Drag::None && !box.isEmpty())
        label=fontMetrics().elidedText(regionLabel(),Qt::ElideRight,qMax(1,width()-40));
    else if(snapped)label=(showDimensions?label+"    ":QString())+"已吸附  ·  按住 Alt 取消";
    else if(!showDimensions && !box.isEmpty())return {};
    if (text) *text = label;
    int w = fontMetrics().horizontalAdvance(label) + 32;
    int x = box.isEmpty() ? (width()-w)/2 : qBound(0, int(box.left()), qMax(0,width()-w));
    int y = box.isEmpty() ? 28 : int(box.top())-43;
    if (y < 0) y = qMin(height()-36, int(box.bottom())+8);
    if (bar && bar->isVisible() && QRect(x,y,w,34).intersects(bar->geometry())) {
        const int below=bar->geometry().bottom()+8;
        y=below+34<=height()?below:qMax(0,bar->y()-42);
    }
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
    auto dirty = QRegion(before.adjusted(-6,-6,6,6)) | after.adjusted(-6,-6,6,6);
    dirty -= before.intersected(after).adjusted(6,6,-6,-6);
    update(dirty | oldBadge.adjusted(-2,-2,2,2) | badge(newBox).adjusted(-2,-2,2,2));
}

static QPointF grip(QRectF box, int x, int y)
{
    return box.center()+QPointF(x*box.width()/2,y*box.height()/2);
}

void Overlay::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    if(reedit) p.fillRect(rect(),Qt::white);
    if(isWindow())p.drawImage(rect(),frame);
    else {
        const auto r=event->rect();
        const qreal sx=qreal(frame.width())/width(),sy=qreal(frame.height())/height();
        p.drawImage(r,frame,QRectF(r.x()*sx,r.y()*sy,r.width()*sx,r.height()*sy));
    }
    const auto box = displayBox();
    if (bar && (!doc.marks.isEmpty() || preview)) {
        p.save();
        if(!reedit)p.setClipRect(box);
        p.scale(qreal(width())/frame.width(),qreal(height())/frame.height());
        const QRect area=p.worldTransform().inverted().mapRect(QRectF(event->rect()))
                         .toAlignedRect().adjusted(-2,-2,2,2).intersected(reedit?frame.rect():selected);
        auto ink=doc.layer(area,preview ? &*preview : nullptr,textIndex,peek);
        if (!ink.isNull()) p.drawImage(area.topLeft(),ink);
        else if (!area.isEmpty()) p.fillRect(area,QColor("#172234"));
        p.restore();
    }
    QPainterPath shade;
    shade.addRect(QRectF(rect()));
    if (!box.isEmpty()) shade.addRect(box);
    p.fillPath(shade, QColor(6, 17, 35, shadeAlpha));
    if (!box.isEmpty()) {
        const bool hover=!bar && drag==Drag::None && hovered>=0;
        const QColor border(hover && level?"#00967c":"#3184ff");
        p.setPen(QPen(border, 2));
        p.drawRect(box);
        if(snapped){
            p.setPen(QPen(QColor("#00ac88"),3));
            if(snapped.testFlag(Qt::TopEdge))p.drawLine(box.topLeft(),box.topRight());
            if(snapped.testFlag(Qt::BottomEdge))p.drawLine(box.bottomLeft(),box.bottomRight());
            if(snapped.testFlag(Qt::LeftEdge))p.drawLine(box.topLeft(),box.bottomLeft());
            if(snapped.testFlag(Qt::RightEdge))p.drawLine(box.topRight(),box.bottomRight());
        }
        if (hover || (bar && (!reedit || bar->cropMode) && picked.isEmpty() && bar->tool==Tool::Move)) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing);
            p.setBrush(border);
            p.setPen(QPen(Qt::white,1.5));
            for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++)
                if (x || y) p.drawEllipse(grip(box,x,y),5,5);
            p.restore();
        }
    }
    drawObjects(p);
    if(bar && magnifier && !input && displayBox().contains(pointer))drawAssist(p);
    if(reedit && !bar->cropMode)return;
    if (!bar && (guides || magnifier)) drawAssist(p);
    QString text;
    const auto pill = badge(box, &text);
    if(pill.isEmpty())return;
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(!error.isEmpty() ? QColor("#b13527") : QColor(14, 28, 51, 238));
    p.drawRoundedRect(pill,8,8);
    p.setPen(Qt::white);
    p.drawText(pill,Qt::AlignCenter,text);
}

void Overlay::beginReedit(const PinDocument &pin)
{
    reedit=true;
    doubleCopy=false;
    setWindowTitle("Cloudscreen · 贴图再编辑");
    doc.restore(pin);
    if(isWindow())doc.enablePreviewCache();
    selected=doc.crop;
    edit();
}

void Overlay::edit()
{
    doc.crop=selected;
    bar=new EditorBar(doc.history,this,reedit);
    magnifier=false;
    guides=false;
    bindOperations();
    emit editorReady(bar);
    connect(bar,&EditorBar::cancelRequested,this,&QDialog::reject);
    if(!reedit)connect(bar,&EditorBar::scrollRequested,this,[this]{
        if(writing || drag!=Drag::None)return;
        if(input || !doc.marks.isEmpty()){
            QToolTip::showText(mapToGlobal(rect().center()),"长截图需要未标注的选区，请先取消输入或撤销标注",this);
            return;
        }
        auto area=displayBox().toAlignedRect();
        area.moveTopLeft(mapToGlobal(area.topLeft()));
        emit scrollRequested(doc.crop,area);
    });
    connect(bar,&EditorBar::copyRequested,this,&Overlay::copyNow);
    connect(bar,&EditorBar::splitRequested,this,[this]{submit(Output::Split);});
    connect(bar,&EditorBar::saveRequested,this,[this]{submit(Output::Save);});
    connect(bar,&EditorBar::pinRequested,this,[this]{submit(Output::Pin);});
    connect(bar,&EditorBar::doneRequested,this,[this]{submit(Output::Done);});
    if(reedit) connect(this,&QDialog::finished,bar,&QWidget::hide);
    connect(bar,&EditorBar::toolChanged,this,[this]{finishText(true);selectObjects({});sync();});
    connect(bar,&EditorBar::styleChanged,this,[this]{
        if (input) updateTextStyle();
        refreshCursor();
    });
    connect(bar,&EditorBar::historyRequested,this,[this](bool redo){
        finishText(true);
        if (redo) doc.history.redo();
        else doc.history.undo();
    });
    connect(&doc.history,&QUndoStack::indexChanged,this,&Overlay::sync);
    flip = new QShortcut(QKeySequence(Qt::Key_Tab),this);
    connect(flip,&QShortcut::activated,this,[this]{
        if (!writing && drag==Drag::None) {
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
    if(!picked.isEmpty())selectObjects(picked);
    bar->place(displayBox().toAlignedRect(),toolbarFlipped);
    bar->show();
    refreshCursor();
    update();
}

void Overlay::refreshCursor()
{
    if (bar->tool==Tool::Eraser) {
        const int d=qMax(6,qRound(qreal(bar->eraserSize)*width()/frame.width()));
        QPixmap cursor(d+6,d+6);
        cursor.fill(Qt::transparent);
        QPainter p(&cursor);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::white,3));
        p.drawEllipse(3,3,d,d);
        p.setPen(QPen(Qt::black,1));
        p.drawEllipse(3,3,d,d);
        p.end();
        setCursor(QCursor(cursor));
    } else if (bar->tool==Tool::Text) setCursor(Qt::IBeamCursor);
    else setCursor(bar->tool==Tool::Move ? Qt::ArrowCursor : Qt::CrossCursor);
}

void Overlay::submit(Output output)
{
    if (writing || drag!=Drag::None || doc.crop.isEmpty()) return;

    finishText(true);
    writing=true;
    error.clear();
    if (bar) bar->setEnabled(false);
    update();
    if (output==Output::Split) emit splitRequested();
    else if (output==Output::Done) emit doneRequested();
    else if (output==Output::Save) emit saveRequested();
    else if (output==Output::Pin) emit pinRequested();
    else emit copyRequested();
}

void Overlay::setSplitting(bool on)
{
    // Re-edit uses a separate top-level tool window. The long editor docks it.
    if(on){
        bar->hide();
        window()->hide();
    }else{
        window()->show();
        window()->raise();
        bar->show();
        resumeEditing();
    }
}

void Overlay::resumeEditing(QString message)
{
    writing=false;
    bar->setEnabled(true);
    refreshCursor();
    activateWindow();
    setFocus();
    if(!message.isEmpty()) QToolTip::showText(mapToGlobal(visibleRegion().boundingRect().center()),message,this);
}

void Overlay::copyFailed()
{
    outputFailed("复制失败，请按 Ctrl+C 重试");
}

void Overlay::outputFailed(QString message)
{
    writing=false;
    error=message;
    if (!bar) edit();
    bar->setEnabled(true);
    refreshCursor();
    setFocus();
    update();
}

QPoint Overlay::pixel(QPointF pos) const
{
    QPoint point(qRound(pos.x()*frame.width()/width()),qRound(pos.y()*frame.height()/height()));
    if(reedit) {
        point.setX(qBound(0,point.x(),frame.width()-1));
        point.setY(qBound(0,point.y(),frame.height()-1));
    }
    return point;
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
    dragPointer=pos;
    const auto delta=pixel(pos)-pixel(anchor);
    auto box=doc.crop;
    switch (drag) {
    case Drag::Objects:
        transformObjects(pos);
        return;
    case Drag::Marquee:
        lastPointer=pos;update();return;
    case Drag::Crop: {
        auto next=pixelBounds(anchor,pos,size(),frame.size());
        if(!next.isEmpty())changeSelection(next);
        return;
    }
    case Drag::Initial:
        if (!candidate.isEmpty()) {
            if ((pos-anchor).manhattanLength()<3) { changeSelection(candidate); return; }
            candidate={};
        }
        changeSelection(alignedBox(pixelBounds(anchor,pos,size(),frame.size()),
            Qt::LeftEdge|Qt::RightEdge|Qt::TopEdge|Qt::BottomEdge));
        return;
    case Drag::Move:
        changeSelection(moved(box,delta,frame.size()));
        return;
    case Drag::Resize: {
        if(handle.x()<0) box.setLeft(qBound(0,box.left()+delta.x(),box.right()));
        if(handle.x()>0) box.setRight(qBound(box.left(),box.right()+delta.x(),frame.width()-1));
        if(handle.y()<0) box.setTop(qBound(0,box.top()+delta.y(),box.bottom()));
        if(handle.y()>0) box.setBottom(qBound(box.top(),box.bottom()+delta.y(),frame.height()-1));
        Qt::Edges edges;
        if(handle.x())edges|=handle.x()<0?Qt::LeftEdge:Qt::RightEdge;
        if(handle.y())edges|=handle.y()<0?Qt::TopEdge:Qt::BottomEdge;
        changeSelection(alignedBox(box,edges));
        return;
    }
    case Drag::TextMove: {
        const auto original=doc.marks[textIndex].textBounds();
        const int xmax=qMax(box.left(),box.right()-original.width()+1);
        const int ymax=qMax(box.top(),box.bottom()-original.height()+1);
        auto next=original.topLeft()+delta;
        preview->a={qBound(box.left(),next.x(),xmax),qBound(box.top(),next.y(),ymax)};
        update(displayBox().toAlignedRect());
        return;
    }
    case Drag::Draw: {
        const auto previous=preview->b;
        const auto point=constrain?constrainedPoint(preview->a,pixel(pos),preview->tool):pixel(pos);
        preview->b={qBound(box.left(),point.x(),box.right()),qBound(box.top(),point.y(),box.bottom())};
        if (preview->tool==Tool::Pen || preview->tool==Tool::Eraser) {
            auto last=preview->points.last();
            if (last==preview->b) return;
            preview->points.append(preview->b);
            QTransform scale;
            scale.scale(qreal(width())/frame.width(),qreal(height())/frame.height());
            const int pad=qCeil(preview->penWidth())+3;
            update(scale.mapRect(QRect(last,preview->b).normalized()
                                 .adjusted(-pad,-pad,pad,pad)).adjusted(-1,-1,1,1));
            return;
        }
        if (preview->tool==Tool::Mosaic) preview->prepareMask(frame);
        if(reedit) {
            auto dirty=QRect(anchor.toPoint(),displayPoint(preview->b).toPoint()).normalized();
            const QPoint old(qRound(previous.x()*qreal(width())/frame.width()),
                             qRound(previous.y()*qreal(height())/frame.height()));
            dirty|=QRect(anchor.toPoint(),old).normalized();
            const int pad=qCeil((12+6*preview->penWidth())*qMax(qreal(width())/frame.width(),
                                                           qreal(height())/frame.height()))+3;
            update(dirty.adjusted(-pad,-pad,pad,pad));
        } else update(displayBox().toAlignedRect());
        return;
    }
    case Drag::None: return;
    }
}

void Overlay::abortDrag()
{
    snapped={};
    if(drag==Drag::Objects){doc.marks=std::move(originalMarks);doc.invalidate();}
    drag=Drag::None;
    textIndex=-1;
    preview.reset();
    if (bar) sync();
    else reject();
}

void Overlay::mouseDoubleClickEvent(QMouseEvent *e)
{
    if(writing || peek) return;
    if(bar && bar->cropMode){mousePressEvent(e);return;}
    if (bar && !input && e->button()==Qt::LeftButton &&
        (bar->tool==Tool::Text || bar->tool==Tool::Move) && doc.crop.contains(pixel(e->position()))) {
        int hit=doc.hit(pixel(e->position()),1);
        if(hit>=0 && doc.marks[hit].hasNote()){
            const auto &m=doc.marks[hit];
            if(doc.covered(m.bubble()))return;
            selectObjects({});
            beginText(m.b,hit);
            return;
        }
        int i=doc.textAt(pixel(e->position()));
        if (i>=0) {
            if(doc.covered(doc.marks[i].textBounds())) return;
            bar->select(Tool::Text);
            beginText(doc.marks[i].a,i);
            return;
        }
    }
    if (doubleCopy && bar && !input && !writing && drag==Drag::None &&
        doc.hit(pixel(e->position()),2)<0 &&
        bar->tool==Tool::Move && e->button()==Qt::LeftButton &&
        e->modifiers()==Qt::NoModifier && displayBox().contains(e->position()) &&
        handleAt(e->position()).isNull()) {
        copyNow();
        return;
    }
    mousePressEvent(e);
}

void Overlay::beginText(QPoint pos,int index)
{
    textIndex=index;
    editingNote=index>=0?doc.marks[index].hasNote():bar->tool==Tool::Callout;
    textAnchor=pos;
    error.clear();
    if(editingNote && index<0){
        preview=Mark{Tool::Number,pos,pos,bar->color,10+bar->stroke};
        preview->number=doc.nextNumber();
    }
    input=new QPlainTextEdit(this);
    input->setObjectName("textInput");
    input->setLineWrapMode(editingNote?QPlainTextEdit::WidgetWidth:QPlainTextEdit::NoWrap);
    input->setPlaceholderText("输入文字 · Ctrl+Enter 确认");
    input->installEventFilter(this);
    if (index>=0) {
        const auto &mark=doc.marks[index];
        if(!editingNote)bar->textStyle(mark.color,mark.width);
        input->setPlainText(mark.text);
    }
    flip->setEnabled(false);
    connect(input,&QPlainTextEdit::textChanged,this,&Overlay::updateTextStyle);
    updateTextStyle();
    input->show();
    bar->raise();
    input->setFocus();
    if (index>=0) input->selectAll();
    update();
}

void Overlay::updateTextStyle()
{
    if (!input) return;
    const qreal sx=qreal(width())/frame.width(), sy=qreal(height())/frame.height();
    QFont font("Microsoft YaHei UI");
    font.setPixelSize(qMax(8,qRound((editingNote?10+bar->stroke:bar->fontSize)*sy)));
    if (font.pixelSize()!=input->font().pixelSize() || font.family()!=input->font().family())
        input->setFont(font);
    auto bg=bar->color.lightness()>160 ? "#142339" : "#ffffff";
    auto css=QString("QPlainTextEdit{color:%1;background:%2;border:1px solid #3383fa;}")
             .arg(bar->color.name(),bg);
    if (css!=input->styleSheet()) input->setStyleSheet(css);
    int w=220;
    if(!editingNote)for (const auto &line:input->toPlainText().split('\n'))
        w=qMax(w,input->fontMetrics().horizontalAdvance(line)+32);
    w=qMin(w,width());
    const int h=qMin(height(),input->fontMetrics().lineSpacing()*qMin(8,input->blockCount())+30);
    int x=qBound(0,qRound(textAnchor.x()*sx)-5,width()-w);
    int y=qBound(0,qRound(textAnchor.y()*sy)-5,height()-h);
    if(editingNote && textIndex<0){
        int gap=qCeil((10+bar->stroke)*sx)+12;
        int center=qRound(textAnchor.x()*sx);
        x=center+gap+w<=width()?center+gap:qMax(0,center-gap-w);
        y=qBound(0,qRound(textAnchor.y()*sy)-h/2,height()-h);
    }
    if (!reedit && bar->geometry().intersects({x,y,w,h})) {
        if (bar->y()>=h) y=bar->y()-h;
        else if (bar->geometry().bottom()+1+h<=height()) y=bar->geometry().bottom()+1;
    }
    if(!isWindow()){
        auto visible=visibleRegion().boundingRect();
        if(visible.height()>=h)y=qBound(visible.top(),y,visible.bottom()+1-h);
    }
    input->setGeometry(x,y,w,h);
}

bool Overlay::eventFilter(QObject *obj,QEvent *event)
{
    if (input && obj==input && event->type()==QEvent::KeyPress) {
        auto *key=static_cast<QKeyEvent*>(event);
        if (key->matches(QKeySequence::Save) ||
            (!reedit && key->modifiers()==Qt::ControlModifier && key->key()==Qt::Key_T)) {
            submit(key->key()==Qt::Key_T?Output::Pin:Output::Save);
            return true;
        }
        if (key->key()==Qt::Key_Escape) { finishText(false); return true; }
        if ((key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter)
            && key->modifiers().testFlag(Qt::ControlModifier)) {
            finishText(true);
            return true;
        }
    }
    return QDialog::eventFilter(obj,event);
}

void Overlay::finishText(bool commit)
{
    if (!input) return;
    if (commit) QGuiApplication::inputMethod()->commit();
    else QGuiApplication::inputMethod()->reset();
    Mark text{Tool::Text,textAnchor,textAnchor,bar->color,bar->fontSize};
    text.text=input->toPlainText();
    const int index=textIndex;
    textIndex=-1;
    input->hide();
    input->deleteLater();
    input=nullptr;
    flip->setEnabled(true);
    setFocus();
    if(editingNote){
        editingNote=false;
        preview.reset();
        if(commit && text.valid()){
            Mark note=index>=0?doc.marks[index]:Mark{Tool::Number,textAnchor,textAnchor,bar->color,10+bar->stroke};
            if(index<0)note.number=doc.nextNumber();
            note.text=text.text;
            note.fitNote(doc.crop,index<0);
            if(index<0)doc.add(note);
            else {auto next=doc.marks;next[index]=note;doc.change(next);}
        }
        update();
        return;
    }
    if (commit) {
        // Keep short labels inside the crop even when the user clicks at its edge.
        if (text.valid() && (index<0 || text.text!=doc.marks[index].text || text.width!=doc.marks[index].width)) {
            const auto size=text.textBounds().size();
            text.a.setX(qBound(doc.crop.left(),text.a.x(),qMax(doc.crop.left(),doc.crop.right()+1-size.width())));
            text.a.setY(qBound(doc.crop.top(),text.a.y(),qMax(doc.crop.top(),doc.crop.bottom()+1-size.height())));
        }
        if (index>=0) doc.replaceText(index,text);
        else doc.add(text);
    }
    update();
}

void Overlay::mousePressEvent(QMouseEvent *e)
{
    if (writing || peek) return;
    if (input) {finishText(e->button()!=Qt::RightButton); return;}
    if (e->button()==Qt::RightButton) {
        if (!bar || drag!=Drag::None) abortDrag();
        else bar->select(Tool::Move);
        return;
    }
    if (e->button()!=Qt::LeftButton || drag!=Drag::None) return;
    anchor=e->position();
    dragPointer=anchor;
    altHeld=e->modifiers().testFlag(Qt::AltModifier);
    if (!bar) {
        trackPointer(anchor);
        candidate=selected;
        pending=false;
        drag=Drag::Initial;
        update();
        return;
    }
    if(bar->tool==Tool::Callout && doc.crop.contains(pixel(anchor))){
        beginText(pixel(anchor));return;
    }
    if(bar->tool==Tool::Number && doc.crop.contains(pixel(anchor))) {
        Mark m{Tool::Number,pixel(anchor),pixel(anchor),bar->color,10+bar->stroke};
        m.number=doc.nextNumber();
        doc.add(m);return;
    }
    if (bar->tool==Tool::Move) {
        if(objectPress(e)) {
            if(drag!=Drag::None && !bar->docked)bar->hide();
            return;
        }
        if(reedit) return;
        handle=handleAt(anchor);
        if (!handle.isNull()) drag=Drag::Resize;
        else if (displayBox().contains(anchor)) drag=Drag::Move;
    } else if (doc.crop.contains(pixel(anchor))) {
        if (bar->tool==Tool::Text) {
            textIndex=doc.textAt(pixel(anchor));
            if(textIndex>=0 && doc.covered(doc.marks[textIndex].textBounds())) {
                textIndex=-1;
                QToolTip::showText(e->globalPosition().toPoint(),"请先撤销遮盖，再编辑下方文字",this);
                return;
            }
            if (textIndex<0) {beginText(pixel(anchor));return;}
            preview=doc.marks[textIndex];
            drag=Drag::TextMove;
        } else {
            drag=Drag::Draw;
            preview=Mark{bar->tool,pixel(anchor),pixel(anchor),bar->color,bar->stroke};
            applyWidth(*preview,bar->stroke);
            if (bar->tool==Tool::Mosaic) {
                preview->solid=bar->blockSize==0;
                preview->width=bar->blockSize;
            }
            if (bar->tool==Tool::Eraser) preview->width=bar->eraserSize;
            if (bar->tool==Tool::Pen || bar->tool==Tool::Eraser) preview->points.append(preview->a);
        }
    }
    if (drag!=Drag::None) {
        error.clear();
        if(!bar->docked)bar->hide();
        update();
    }
}

void Overlay::mouseMoveEvent(QMouseEvent *e)
{
    if (writing) return;
    altHeld=e->modifiers().testFlag(Qt::AltModifier);
    if (!bar) { trackPointer(e->position()); return; }
    constrain=e->modifiers().testFlag(Qt::ShiftModifier);
    if(magnifier) {
        auto old=lensBox();
        pointer=e->position();
        update(old.adjusted(-2,-2,2,2));update(lensBox().adjusted(-2,-2,2,2));
    }
    if (drag!=Drag::None) { dragTo(e->position()); return; }
    if(bar->tool!=Tool::Move)return;
    if(!bar->cropMode && doc.hit(pixel(e->position()),2)>=0){
        setCursor(Qt::SizeAllCursor);return;
    }
    if(reedit && !bar->cropMode){setCursor(Qt::ArrowCursor);return;}
    auto h=handleAt(e->position());
    if (h.isNull()) setCursor(displayBox().contains(e->position()) ? Qt::SizeAllCursor : Qt::ArrowCursor);
    else if (!h.x()) setCursor(Qt::SizeVerCursor);
    else if (!h.y()) setCursor(Qt::SizeHorCursor);
    else setCursor(h.x()==h.y() ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
}

void Overlay::mouseReleaseEvent(QMouseEvent *e)
{
    if (drag==Drag::None || e->button()!=Qt::LeftButton) return;
    constrain=e->modifiers().testFlag(Qt::ShiftModifier);
    altHeld=e->modifiers().testFlag(Qt::AltModifier);
    dragTo(e->position());
    auto completed=drag;
    drag=Drag::None;
    snapped={};
    if(completed==Drag::Objects){
        auto next=std::move(doc.marks);
        doc.marks=std::move(originalMarks);
        doc.invalidate();doc.change(next);sync();return;
    }
    if(completed==Drag::Marquee){
        auto ids=picked;
        auto box=QRect(pixel(anchor),pixel(lastPointer)).normalized().intersected(doc.crop);
        for(const auto &m:std::as_const(doc.marks))
            if(m.ordinary() && box.contains(m.bounds()))ids.insert(m.id);
        selectObjects(ids);sync();return;
    }
    if (selected.isEmpty()) return;
    if (!bar) {
        if (quick) { doc.crop=selected; copyNow(); }
        else edit();
        return;
    }
    if (preview) {
        auto mark=std::move(*preview);
        preview.reset();
        if (textIndex>=0) {
            int index=textIndex;
            textIndex=-1;
            doc.replaceText(index,mark);
        } else doc.add(mark);
    } else doc.adjust(selected);
    sync();
}

void Overlay::keyPressEvent(QKeyEvent *e)
{
    if (writing || input) return;
    if (e->key()==Qt::Key_Escape) {
        if (drag!=Drag::None) abortDrag();
        else reject();
        return;
    }
    if (!bar || drag!=Drag::None) return;
    if(e->key()==Qt::Key_S && e->modifiers()==Qt::NoModifier){
        submit(Output::Split);
        return;
    }
    if(!reedit && e->key()==Qt::Key_L && e->modifiers()==Qt::NoModifier){
        emit bar->scrollRequested();
        return;
    }
    if(objectKey(e))return;
    if (e->matches(QKeySequence::Undo)) doc.history.undo();
    else if (e->matches(QKeySequence::Redo) ||
             (e->modifiers()==Qt::ControlModifier && e->key()==Qt::Key_Y)) doc.history.redo();
    else if (e->matches(QKeySequence::Copy)) copyNow();
    else if (e->matches(QKeySequence::Save)) submit(Output::Save);
    else if ((!reedit || bar->docked) && e->modifiers()==Qt::ControlModifier && e->key()==Qt::Key_T) submit(Output::Pin);
    else if (e->key()==Qt::Key_Space) bar->select(Tool::Move);
    else if (reedit && (e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter)) submit(Output::Done);
    else if (!reedit && bar->tool==Tool::Move) {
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
