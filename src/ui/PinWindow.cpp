#include "PinWindow.h"
#include "EditorBar.h"
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QToolTip>
#include <cmath>
#include <QPointer>
#include <QTimer>
#include <windows.h>
#include <dwmapi.h>

namespace {
// Only while at least one pin opts into right-click recovery.
// The callback runs on the installing GUI thread. Defer all menu work.
QHash<HWND,PinWindow*> recoverable;
HHOOK rightHook=nullptr;
QPointer<PinWindow> pressed;
bool swallowing=false;

PinWindow *visiblePin(POINT pt)
{
    bool candidate=false;
    RECT rect;
    for(auto it=recoverable.cbegin();it!=recoverable.cend();++it)
        if(GetWindowRect(it.key(),&rect) && PtInRect(&rect,pt)){candidate=true;break;}
    if(!candidate)return nullptr;
    HWND hit=GetAncestor(WindowFromPoint(pt),GA_ROOT);
    int limit=512;
    for(HWND h=GetTopWindow(nullptr);h && --limit;h=GetWindow(h,GW_HWNDNEXT)){
        if(!IsWindowVisible(h)||IsIconic(h)||!GetWindowRect(h,&rect)||!PtInRect(&rect,pt))continue;

        DWORD cloaked=0;
        DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloaked,sizeof cloaked);
        if(cloaked)continue;
        if(auto *pin=recoverable.value(h))return pin;
        if(h==hit || !(GetWindowLongPtr(h,GWL_EXSTYLE)&WS_EX_TRANSPARENT))return nullptr;
    }
    return nullptr;
}

LRESULT CALLBACK rightButton(int code,WPARAM msg,LPARAM data)
{
    if(code==HC_ACTION && msg==WM_RBUTTONDOWN){
        pressed=visiblePin(reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt);
        swallowing=!pressed.isNull();
        if(swallowing)return 1;
    }
    if(code==HC_ACTION && msg==WM_RBUTTONUP && swallowing){
        swallowing=false;
        QPointer<PinWindow> target=pressed;
        pressed.clear();
        if(target && visiblePin(reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt)==target){
            QTimer::singleShot(0,target,[target]{
                if(!target || !target->through() || !target->isVisible() ||
                   !recoverable.contains(HWND(target->winId())))return;
                auto menu=new QMenu(target);
                menu->setObjectName("throughMenu");
                menu->setAttribute(Qt::WA_DeleteOnClose);
                menu->addAction("取消鼠标穿透",target,[target]{if(target)target->setThrough(false);});
                menu->popup(QCursor::pos());
            });
        }
        return 1;
    }
    return CallNextHookEx(nullptr,code,msg,data);
}

void watch(PinWindow *pin,bool enable)
{
    recoverable.removeIf([pin](auto it){return it.value()==pin;});
    if(enable)recoverable.insert(HWND(pin->winId()),pin);
    if(recoverable.isEmpty() && rightHook){
        UnhookWindowsHookEx(rightHook);
        rightHook=nullptr;
        pressed.clear();
        swallowing=false;
    }else if(!recoverable.isEmpty() && !rightHook){
        rightHook=SetWindowsHookExW(WH_MOUSE_LL,rightButton,GetModuleHandleW(nullptr),0);
    }
}
}

PinWindow::~PinWindow(){watch(this,false);}

void PinWindow::setInputOptions(bool allow,bool right)
{
    allowThrough=allow;
    rightRestore=right;
    if(!allow)setThrough(false);
    watch(this,through() && allow && right);
}


PinWindow::PinWindow(QImage image) : PinWindow(PinDocument::fromImage(image)) {}

PinWindow::PinWindow(PinDocument data)
    : QWidget(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint),
      document(std::move(data))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_QuitOnClose,false);
    setWindowTitle("Cloudscreen · 贴图");
    setCursor(Qt::OpenHandCursor);
}

void PinWindow::commit(PinDocument next)
{
    const bool cropped=next.image.size()!=image().size();
    document=std::move(next);
    scaledPin={};
    if(cropped)resize((image().size()*(zoom/devicePixelRatioF())).expandedTo({1,1}));
    update();
}

void PinWindow::setThrough(bool enabled)
{
    if(through()==enabled)return;
    auto bounds=geometry();
    bool shown=isVisible();
    auto opacity=windowOpacity();
    setWindowFlag(Qt::WindowTransparentForInput,enabled);
    setGeometry(bounds);
    setWindowOpacity(opacity);
    if(shown) {
        setAttribute(Qt::WA_ShowWithoutActivating);
        show();
        setAttribute(Qt::WA_ShowWithoutActivating,false);
    }
    watch(this,enabled && allowThrough && rightRestore);
    emit throughChanged();
}

void PinWindow::setBehavior(int opacity,int step,bool copyOnDouble,bool editOnDouble)
{
    if(qAbs(windowOpacity()-opacity/100.)>0.004)setWindowOpacity(opacity/100.);
    zoomStep=step/100.;
    doubleCopies=copyOnDouble;
    doubleEdits=editOnDouble;
}

void PinWindow::present(QRect area,QPoint origin,bool center)
{
    QSize size=image().size();
    if (center || longForm) {
        const auto limit=area.size()*(devicePixelRatioF()*0.85);
        if (size.width()>limit.width() || size.height()>limit.height())
            size.scale(limit,Qt::KeepAspectRatio);
        zoom=qreal(qMax(size.width(),size.height()))/qMax(image().width(),image().height());
    }
    resize((size/devicePixelRatioF()).expandedTo({1,1}));
    place(center?area.center()-rect().center():origin);
    // A first activation can load input services synchronously. Let the
    // backing store present the long image before requesting keyboard focus.
    activateAfterPaint=longForm;
    if(longForm)setAttribute(Qt::WA_ShowWithoutActivating);
    show();
    raise();
    if(longForm)setAttribute(Qt::WA_ShowWithoutActivating,false);
    else activateWindow();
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
    if(longForm && zoom<1){
        const QSize pixels=size()*devicePixelRatioF();
        if(scaledPin.size()!=pixels){
            scaledPin=image().scaled(pixels,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            scaledPin.setDevicePixelRatio(devicePixelRatioF());
        }
        if(scaledPin.isNull())p.drawImage(rect(),image());
        else p.drawImage(QPointF(),scaledPin);
    }else p.drawImage(rect(),image());
    p.setBrush(Qt::NoBrush);
    p.setPen(QColor(32,54,84,135));
    p.drawRect(rect().adjusted(0,0,-1,-1));
    if(activateAfterPaint){
        activateAfterPaint=false;
        const HWND foreground=GetForegroundWindow();
        QTimer::singleShot(0,this,[this,foreground]{
            if(isVisible() && !isMinimized() && !through() && !isActiveWindow()
               && GetForegroundWindow()==foreground)activateWindow();
        });
    }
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
    const qreal limit=longForm ? qMin(4.,30000.*devicePixelRatioF()/image().height())
                               : devicePixelRatioF()*qMin(2.*area.width()/image().width(),
                                                          2.*area.height()/image().height());
    factor=qMin(factor,limit);
    const QPoint origin=pos()+(anchor*(1-factor/zoom)).toPoint();
    zoom=factor;
    resize((image().size()*(zoom/devicePixelRatioF())).expandedTo({1,1}));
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
    if(doubleEdits) { if(!saving)emit editRequested(); }
    else if(doubleCopies)emit copyRequested();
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
    if (e->key()==Qt::Key_E && e->modifiers()==Qt::ControlModifier) {
        if (!saving && !e->isAutoRepeat()) emit editRequested();
    } else if (e->matches(QKeySequence::Copy)) emit copyRequested();
    else if (e->matches(QKeySequence::Save)) save();
    else if (e->key()==Qt::Key_Escape) close();
}

void PinWindow::contextMenuEvent(QContextMenuEvent *e)
{
    auto *menu=new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addAction(EditorBar::editIcon(),"再编辑\tCtrl+E",this,&PinWindow::editRequested)->setEnabled(!saving);
    menu->addAction(EditorBar::splitIcon(),"图片分割…",this,&PinWindow::splitRequested)->setEnabled(!saving);
    menu->addSeparator();
    if(allowThrough)menu->addAction(rightRestore?"鼠标穿透（右键恢复）":"鼠标穿透（从托盘恢复）",this,[this]{
        setThrough(true);
        QToolTip::showText(mapToGlobal(rect().center()),rightRestore && rightHook ?
            "右键贴图取消穿透，也可从托盘恢复全部贴图" : "请右键托盘图标，关闭所有贴图的鼠标穿透",this,{},2600);
    })->setEnabled(!saving);
    menu->addAction("复制\tCtrl+C",this,&PinWindow::copyRequested);
    menu->addAction("另存为 PNG\tCtrl+S",this,&PinWindow::save)->setEnabled(!saving);
    menu->addSeparator();
    menu->addAction("关闭\tEsc",this,&QWidget::close)->setEnabled(!saving);
    menu->popup(e->globalPos());
}
