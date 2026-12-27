#include "Overlay.h"
#include "../core/Selection.h"
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>

Overlay::Overlay(QImage image)
    : QDialog(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint),
      frame(std::move(image))
{
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::CrossCursor);
    setWindowTitle("C_Screen · 框选");
}

void Overlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.drawImage(rect(), frame);
    const QRectF box(selected.x() * qreal(width()) / frame.width(),
                     selected.y() * qreal(height()) / frame.height(),
                     selected.width() * qreal(width()) / frame.width(),
                     selected.height() * qreal(height()) / frame.height());
    QPainterPath shade;
    shade.addRect(QRectF(rect()));
    if (!box.isEmpty()) shade.addRect(box);
    p.fillPath(shade, QColor(6, 17, 35, 128));
    if (!box.isEmpty()) {
        p.setPen(QPen(QColor("#45e6c1"), 2));
        p.drawRect(box);
    }
    QFont font("Microsoft YaHei UI");
    font.setPixelSize(14);
    p.setFont(font);
    QString text = box.isEmpty() ? QStringLiteral("拖动框选    ·    松开复制    ·    Esc 或右键取消")
        : QString("%1 × %2 px").arg(selected.width()).arg(selected.height());
    int w = p.fontMetrics().horizontalAdvance(text) + 32;
    int x = box.isEmpty() ? (width()-w)/2 : qBound(0, int(box.left()), qMax(0,width()-w));
    int y = box.isEmpty() ? 28 : int(box.top())-43;
    if (y < 0) y = qMin(height()-36, int(box.bottom())+8);
    QRect pill(x,y,w,34);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(14, 28, 51, 238));
    p.drawRoundedRect(pill,8,8);
    p.setPen(Qt::white);
    p.drawText(pill,Qt::AlignCenter,text);
}

void Overlay::mousePressEvent(QMouseEvent *e)
{
    if (e->button()==Qt::RightButton) { reject(); return; }
    if (e->button()!=Qt::LeftButton) return;
    anchor=e->position();
    dragging=true;
    selected={};
    update();
}

void Overlay::mouseMoveEvent(QMouseEvent *e)
{
    if (!dragging) return;
    selected=pixelBounds(anchor,e->position(),size(),frame.size());
    update();
}

void Overlay::mouseReleaseEvent(QMouseEvent *e)
{
    if (!dragging || e->button()!=Qt::LeftButton) return;
    dragging=false;
    selected=pixelBounds(anchor,e->position(),size(),frame.size());
    if (selected.isEmpty()) update();
    else accept();
}

void Overlay::keyPressEvent(QKeyEvent *e)
{
    if (e->key()==Qt::Key_Escape) reject();
    else e->ignore();
}
