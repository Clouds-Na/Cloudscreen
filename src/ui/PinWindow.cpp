#include "PinWindow.h"
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QToolTip>
#include <cmath>

PinWindow::PinWindow(QImage image)
    : QWidget(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint),
      source(std::move(image))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_QuitOnClose,false);
    setWindowTitle("C_Screen · 贴图");
    setCursor(Qt::OpenHandCursor);
}

void PinWindow::setBehavior(int opacity,int step,bool copyOnDouble)
{
    if(qAbs(windowOpacity()-opacity/100.)>0.004)setWindowOpacity(opacity/100.);
    zoomStep=step/100.;
    doubleCopies=copyOnDouble;
}

void PinWindow::present(QRect area,QPoint origin,bool center)
{
    QSize size=source.size();
    if (center) {
        const auto limit=area.size()*(devicePixelRatioF()*0.85);
        if (size.width()>limit.width() || size.height()>limit.height())
            size.scale(limit,Qt::KeepAspectRatio);
        zoom=qreal(qMax(size.width(),size.height()))/qMax(source.width(),source.height());
    }
    resize((size/devicePixelRatioF()).expandedTo({1,1}));
    place(center?area.center()-rect().center():origin);
    show();
    raise();
    activateWindow();
}

void PinWindow::place(QPoint origin)
{
    // Leave a draggable portion visible even at high magnification.
    const QRect area=screen()->geometry();
    const int x=qMin(width(),32), y=qMin(height(),32);
    move(qBound(area.left()+x-width(),origin.x(),area.right()+1-x),
         qBound(area.top()+y-height(),origin.y(),area.bottom()+1-y));
}

void PinWindow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(),Qt::white);
    p.setRenderHint(QPainter::SmoothPixmapTransform,zoom<1);
    p.drawImage(rect(),source);
    p.setPen(QColor(32,54,84,135));
    p.drawRect(rect().adjusted(0,0,-1,-1));
}

void PinWindow::mousePressEvent(QMouseEvent *e)
{
    if (e->button()==Qt::LeftButton) offset=e->globalPosition().toPoint()-pos();
}

void PinWindow::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons()&Qt::LeftButton) place(e->globalPosition().toPoint()-offset);
}

void PinWindow::scaleAt(qreal factor,QPointF anchor)
{
    // Avoid allocating a screen-sized multiple of an arbitrary clipboard image.
    const auto area=screen()->geometry();
    const qreal limit=devicePixelRatioF()*qMin(2.*area.width()/source.width(),
                                               2.*area.height()/source.height());
    factor=qMin(factor,limit);
    const QPoint origin=pos()+(anchor*(1-factor/zoom)).toPoint();
    zoom=factor;
    resize((source.size()*(zoom/devicePixelRatioF())).expandedTo({1,1}));
    place(origin);
}

void PinWindow::wheelEvent(QWheelEvent *e)
{
    const qreal step=std::pow(1.+zoomStep,e->angleDelta().y()/120.);
    scaleAt(qBound(qMin(0.1,zoom),zoom*step,4.),e->position());
}

void PinWindow::mouseDoubleClickEvent(QMouseEvent *e)
{
    if(e->button()!=Qt::LeftButton)return;
    if(doubleCopies)emit copyRequested();
    else scaleAt(1,e->position());
}

void PinWindow::save()
{
    if (saving) return;
    saving=true;
    emit saveRequested();
}

void PinWindow::saveFinished(const QString &error)
{
    saving=false;
    setCursor(Qt::OpenHandCursor);
    if (!error.isEmpty()) QToolTip::showText(mapToGlobal(rect().center()),"保存失败，请重试："+error,this);
}

void PinWindow::closeEvent(QCloseEvent *e)
{
    if (saving) e->ignore();
    else e->accept();
}

void PinWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Copy)) emit copyRequested();
    else if (e->matches(QKeySequence::Save)) save();
    else if (e->key()==Qt::Key_Escape) close();
}

void PinWindow::contextMenuEvent(QContextMenuEvent *e)
{
    auto *menu=new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addAction("复制\tCtrl+C",this,&PinWindow::copyRequested);
    menu->addAction("另存为 PNG\tCtrl+S",this,&PinWindow::save)->setEnabled(!saving);
    menu->addSeparator();
    menu->addAction("关闭\tEsc",this,&QWidget::close)->setEnabled(!saving);
    menu->popup(e->globalPos());
}
