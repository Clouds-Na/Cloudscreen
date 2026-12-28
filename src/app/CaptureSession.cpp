#include "CaptureSession.h"
#include "Settings.h"
#include "../platform/WindowDetector.h"
#include "../ui/EditorBar.h"
#include "../ui/Overlay.h"
#include "../ui/PinWindow.h"
#include <QClipboard>
#include <QToolTip>
#include <QApplication>
#include <QScreen>
#include <algorithm>

CaptureSession::CaptureSession(std::function<QImage(QScreen*)> grab,
                               std::function<bool(const QImage&)> write)
    : capture(std::move(grab)), copy(std::move(write))
{
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, &CaptureSession::takeSnapshot);
    connect(&saver,&PngSaver::manualCopyRequested,this,[this](const QImage &image){
        if(!copy(image))emit outputWarning("PNG 已保存，但复制失败。");
    });
    connect(&saver,&PngSaver::automaticFinished,this,[this](QString error){
        if(!error.isEmpty())emit outputWarning("已复制，自动保存失败："+error);
    });
}

CaptureSession::~CaptureSession() { stop(); }

void CaptureSession::setSettings(Settings *prefs)
{
    if(settings)disconnect(settings,nullptr,this,nullptr);
    settings=prefs;
    saver.settings=prefs;
    if(settings)connect(settings,&Settings::changed,this,[this]{
        for(auto *pin:pins)configurePin(pin);
    });
}

void CaptureSession::configurePin(PinWindow *pin)
{
    if(!settings)return;
    const auto &p=settings->get();
    pin->setInputOptions(p.allowThrough,p.rightRestore);
    pin->setBehavior(p.pinOpacity,p.zoomStep,p.doubleClickCopies,p.doubleClickEdits);
}

bool CaptureSession::hasThroughPins() const
{
    for(auto *pin:pins)if(pin->through())return true;
    return false;
}

void CaptureSession::restoreInput()
{
    for(auto *pin:pins)pin->setThrough(false);
}

void CaptureSession::togglePins()
{
    if(active)return;
    if(hiddenPins.isEmpty()){
        for(auto *pin:pins)if(pin->isVisible() && !pin->isMinimized()){
            hiddenPins.insert(pin);
            pin->hide();
        }
    }else{
        for(auto *pin:hiddenPins){
            pin->setAttribute(Qt::WA_ShowWithoutActivating);
            pin->show();
            pin->setAttribute(Qt::WA_ShowWithoutActivating,false);
        }
        hiddenPins.clear();
    }
    emit pinsChanged();
}

void CaptureSession::start(int delayMs, bool quick)
{
    if (active) return;
    active = true;
    quickCopy = quick;
    timer.start(delayMs);
}

void CaptureSession::stop()
{
    timer.stop();
    active = false;
    if (overlay) {
        disconnect(overlay, nullptr, this, nullptr);
        delete overlay.data();
    }
    while (!pins.isEmpty()) delete *pins.begin();
}

bool CaptureSession::pinClipboard()
{
    if (active) return false;
    return pin(PinDocument::fromImage(QApplication::clipboard()->image()),{},true);
}

PinWindow *CaptureSession::pin(PinDocument document,QPoint origin,bool center)
{
    auto *screen=QApplication::primaryScreen();
    if (!screen || document.image.isNull()) return nullptr;
    auto *window=new PinWindow(std::move(document));
    connect(window,&PinWindow::editRequested,this,[this,window]{ reedit(window); });
    connect(window,&PinWindow::throughChanged,this,&CaptureSession::pinsChanged);
    pins.insert(window);
    connect(window,&QObject::destroyed,this,[this,window]{
        pins.remove(window);
        suspendedPins.removeAll(window);
        hiddenPins.remove(window);
        emit pinsChanged();
    });
    connect(window,&PinWindow::saveRequested,this,[this,window]{
        saver.choose(window,window->image(),[window](PngSaver::Result,QString error){
            window->saveFinished(error);
        });
    });
    connect(window,&PinWindow::copyRequested,this,[this,window]{
        if (!copy(window->image()))
            QToolTip::showText(window->mapToGlobal(window->rect().center()),"复制失败，请重试",window);
    });
    window->setScreen(screen);
    configurePin(window);
    const bool restoring=!suspendedPins.isEmpty();
    if (restoring) restorePins();
    window->present(screen->availableGeometry(),origin,center);
    if (window->isVisible()) return window;
    delete window;
    if (restoring) suspendPins();
    return nullptr;
}

void CaptureSession::reedit(PinWindow *window)
{
    if(active || QApplication::activeModalWidget()) {
        QToolTip::showText(window->mapToGlobal(window->rect().center()),"请先完成当前操作",window);
        return;
    }
    active=true;
    auto *view=new Overlay(window->content().base);
    overlay=view;
    const QPointer<PinWindow> target(window);
    view->setScreen(window->screen());
    view->setGeometry(window->geometry());
    bindPreferences(view);
    connect(window,&QObject::destroyed,view,&QDialog::reject);
    connect(view,&Overlay::pinRequested,this,[this,view]{
        QPointer<PinWindow> created=pin(view->pinDocument(),view->selectionOrigin()+QPoint(24,24),false);
        if(!created) {
            view->resumeEditing("创建新贴图失败，请重试");
            return;
        }
        // Finish without committing the draft to its original window.
        view->reject();
        if(created){created->raise();created->activateWindow();}
    });
    connect(view,&Overlay::doneRequested,this,[view,target]{
        auto next=view->pinDocument();
        if(next.image.isNull()) {
            view->resumeEditing("无法合成图片，请重试或取消");
            return;
        }
        if(target) {
            auto origin=view->selectionOrigin();
            target->commit(std::move(next));
            target->move(origin);
        }
        view->accept();
    });
    connect(view,&Overlay::copyRequested,this,[this,view]{
        const auto image=view->selection();
        const bool ok=!image.isNull() && copy(image);
        if(overlay==view) view->resumeEditing(ok?"已复制图片":"复制失败，请重试");
    });
    connect(view,&Overlay::saveRequested,this,[this,view]{
        saver.choose(view,view->selection(),[this,view](PngSaver::Result result,QString error){
            if(overlay!=view) return;
            if(result==PngSaver::Result::Failed) view->resumeEditing("保存失败："+error);
            else view->resumeEditing(result==PngSaver::Result::Saved?"已保存 PNG":QString());
        });
    });
    connect(view,&QDialog::finished,this,[this,view,target]{
        if(overlay!=view) return;
        overlay.clear();
        view->deleteLater();
        active=false;
        if(target) {
            target->show();
            target->raise();
            target->activateWindow();
        }
    });
    // The first paint must include all previous masks.
    view->beginReedit(window->content());
    window->hide();
    view->show();
    view->raise();
    view->activateWindow();
}

void CaptureSession::suspendPins()
{
    for (auto *pin:pins) {
        if (!pin->isVisible() || pin->isMinimized()) continue;
        suspendedPins.append(pin);
    }
    if (suspendedPins.isEmpty()) return;
    if (suspendedPins.size()>1) {
        const auto order=Desktop::stackingOrder();
        std::sort(suspendedPins.begin(),suspendedPins.end(),[&](auto *a,auto *b){
            return order.indexOf(a->winId())>order.indexOf(b->winId());
        });
    }
    for (auto *pin:suspendedPins) Desktop::hideForCapture(*pin);
    Desktop::syncHiddenWindows();
}

void CaptureSession::restorePins()
{
    while (!suspendedPins.isEmpty()) {
        auto *pin=suspendedPins.takeFirst();
        const bool previous=pin->testAttribute(Qt::WA_ShowWithoutActivating);
        pin->setAttribute(Qt::WA_ShowWithoutActivating);
        pin->show();
        pin->setAttribute(Qt::WA_ShowWithoutActivating,previous);
    }
}

void CaptureSession::bindPreferences(Overlay *view)
{
    if(settings)view->setScreenWidth(settings->get().screenWidth);
    connect(view,&Overlay::editorReady,this,[this](EditorBar *bar){
        if(!settings)return;
        const auto &s=settings->get();
        bar->restoreTools(s.lastTool,s.mosaic,s.defaultColor);
        bar->restoreStyle(s.color,s.width,s.fontSize);
        connect(bar,&EditorBar::toolPicked,settings,&Settings::rememberTool);
        connect(bar,&EditorBar::preferenceChanged,settings,&Settings::remember);
    });
}

void CaptureSession::takeSnapshot()
{
    auto *screen = QApplication::primaryScreen();
    const auto prefs=settings ? settings->get() : Preferences{};
    if (prefs.hidePins) suspendPins();
    const auto stamp=prefs.includeCursor ? Desktop::freezePointer() : Desktop::PointerStamp{};
    QImage frame = screen ? capture(screen) : QImage();
    if (frame.isNull()) {
        finish("无法采集主屏，请检查显示器后重试。", true);
        return;
    }
    if (stamp) stamp(frame);
    const auto windows=prefs.detectWindows ? WindowDetector::snapshot(frame.size()) : QList<QRect>{};
    outcome.clear();
    overlay = new Overlay(std::move(frame),quickCopy);
    if(settings)overlay->setAppearance(settings->get().showDimensions,settings->get().shadeTransparency);
    bindPreferences(overlay);
    overlay->setScreen(screen);
    overlay->setGeometry(screen->geometry());
    overlay->setAssist(prefs.guides,prefs.magnifier,prefs.doubleCopy,windows);
    connect(screen, &QScreen::geometryChanged, overlay, &QDialog::reject);
    connect(screen, &QObject::destroyed, overlay, &QDialog::reject);
    connect(overlay,&Overlay::saveRequested,this,[this]{
        auto *view=overlay.data();
        saver.choose(view,view->selection(),[this,view](PngSaver::Result result,QString error){
            if (overlay!=view) return;
            if (result==PngSaver::Result::Saved) {
                outcome="已保存 PNG 图片。";
                view->accept();
            } else {
                view->outputFailed(error.isEmpty()?QString():"保存失败，请按 Ctrl+S 重试："+error);
            }
        });
    });
    connect(overlay,&Overlay::pinRequested,this,[this]{
        if (!pin(overlay->pinDocument(),overlay->selectionOrigin(),false)) {
            overlay->outputFailed("创建贴图失败，请重试");
            return;
        }
        outcome="已创建悬浮贴图。";
        overlay->accept();
    });
    connect(overlay, &Overlay::copyRequested, this, [this]{
        auto image=overlay->selection();
        if (image.isNull() || !copy(image)) {
            if (overlay) overlay->copyFailed();
            return;
        }
        saver.queueAutoSave(image);
        if (overlay) overlay->accept();
    });
    connect(overlay, &QDialog::finished, this, [this](int result) {
        auto *view = overlay.data();
        overlay.clear();
        view->deleteLater();
        if (result != QDialog::Accepted) {
            finish("已取消，剪贴板未更改。");
            return;
        }
        if (!outcome.isEmpty()) {
            finish(outcome);
            return;
        }
        const auto size = view->selectionSize();
        finish(QString("已复制 %1 × %2 像素，可按 Ctrl+V 粘贴。")
               .arg(size.width()).arg(size.height()));
    });
    overlay->showFullScreen();
    overlay->raise();
    overlay->activateWindow();
}

void CaptureSession::finish(const QString &message, bool error)
{
    active = false;
    restorePins();
    emit completed(message, error);
}
