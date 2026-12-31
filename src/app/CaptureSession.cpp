#include "CaptureSession.h"
#include "Settings.h"
#include "../platform/WindowDetector.h"
#include "../ui/EditorBar.h"
#include "../ui/Overlay.h"
#include "../ui/ScrollPanel.h"
#include "../ui/LongEditor.h"
#include "../ui/SplitDialog.h"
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
    if(splitter)delete splitter.data();
    if(longEditor)delete longEditor.data();
    if (overlay) {
        disconnect(overlay, nullptr, this, nullptr);
        delete overlay.data();
    }
    if(scrolling)delete scrolling.data();
    while (!pins.isEmpty()) delete *pins.begin();
}

bool CaptureSession::pinClipboard()
{
    if (active) return false;
    return pin(PinDocument::fromImage(QApplication::clipboard()->image()),{},true);
}

PinWindow *CaptureSession::pin(PinDocument document,QPoint origin,bool center,bool longForm)
{
    auto *screen=QApplication::primaryScreen();
    if (!screen || document.image.isNull()) return nullptr;
    auto *window=new PinWindow(std::move(document));
    window->setLongForm(longForm);
    connect(window,&PinWindow::editRequested,this,[this,window]{ reedit(window); });
    connect(window,&PinWindow::splitRequested,this,[this,window]{splitImage(window->image(),window);});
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
    if(window->isLongForm()){
        editLong(window->content(),window);
        return;
    }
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

void CaptureSession::splitImage(QImage image,PinWindow *source)
{
    if(active || QApplication::activeModalWidget())return;
    if(image.isNull()){emit outputWarning("未读到图片，请重新选择或复制图片");return;}
    active=true;
    showSplit(std::move(image),nullptr,source,false);
}

void CaptureSession::showSplit(QImage image,Overlay *editor,PinWindow *source,bool captureMode)
{
    auto origin=captureMode?SplitDialog::Capture:editor?SplitDialog::Reedit:SplitDialog::Standalone;
    auto dialog=new SplitDialog(std::move(image),copy,settings,origin);
    splitter=dialog;
    if(editor)editor->setSplitting(true);
    if(source)source->hide();
    connect(dialog,&QDialog::finished,this,[this,dialog,view=QPointer<Overlay>(editor),pin=QPointer<PinWindow>(source),captureMode](int code){
        splitter.clear();
        dialog->deleteLater();
        if(view && overlay==view){
            if(captureMode && code==QDialog::Accepted){
                outcome="已完成图片分割。";
                view->accept();
            }else view->setSplitting(false);
        }else{
            active=false;
            if(pin){pin->show();pin->raise();pin->activateWindow();}
        }
    });
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

void CaptureSession::bindPreferences(Overlay *view,bool captureMode)
{
    connect(view,&Overlay::splitRequested,this,[this,view,captureMode]{
        auto image=view->selection();
        if(image.isNull()){view->resumeEditing("无法合成图片，请重试");return;}
        showSplit(std::move(image),view,nullptr,captureMode);
    });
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
    const auto windows=prefs.detectWindows ? WindowDetector::snapshot(frame.size()) : QList<WindowDetector::Target>{};
    outcome.clear();
    overlay = new Overlay(std::move(frame),quickCopy);
    if(settings)overlay->setAppearance(settings->get().showDimensions,settings->get().shadeTransparency);
    bindPreferences(overlay,true);
    overlay->setScreen(screen);
    overlay->setGeometry(screen->geometry());
    overlay->setAssist(prefs.guides,prefs.magnifier,prefs.doubleCopy,windows,prefs.snapEdges);
    connect(screen, &QScreen::geometryChanged, overlay, &QDialog::reject);
    connect(screen, &QObject::destroyed, overlay, &QDialog::reject);
    connect(overlay,&Overlay::scrollRequested,this,&CaptureSession::startScroll);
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
                finish("已取消截图。");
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

void CaptureSession::startScroll(QRect pixels,QRect area)
{
    if(!overlay || scrolling)return;
    auto *screen=overlay->screen();

    if(pixels.width()<80 || pixels.height()<100 || qint64(pixels.width())*pixels.height()>ScrollStitch::maxPixels){
        overlay->outputFailed("请选择至少 80 × 100 像素、最多 2400 万像素的正文区域");
        return;
    }
    QPointer<QScreen> source=screen;
    auto sample=[this,source,pixels]()->QImage{
        if(!source || source!=QApplication::primaryScreen())return {};
        auto native=capture.target<QImage(*)(QScreen*)>();
        if(native && *native==Desktop::capture)return Desktop::captureRegion(source,pixels);
        auto frame=capture(source);
        return frame.rect().contains(pixels)?frame.copy(pixels):QImage();
    };
    auto panel=new ScrollPanel(sample);
    auto native=capture.target<QImage(*)(QScreen*)>();
    if(native && *native==Desktop::capture && QApplication::platformName()=="windows"){
        const QSize desktop=screen->size()*screen->devicePixelRatio();
        panel->useThreadedCapture(pixels.size(),[desktop,pixels]{
            return Desktop::captureNativeRegion(desktop,pixels);
        });
    }
    panel->setScreen(screen);

    QToolTip::hideText();
    Desktop::hideLauncher(*overlay);
    if(!panel->begin(area)){
        delete panel;
        overlay->showFullScreen();
        overlay->outputFailed("请在选区上、下或侧面留出约 70 像素后重试");
        return;
    }
    scrolling=panel;
    disconnect(overlay,nullptr,this,nullptr);
    overlay->deleteLater();
    overlay.clear();
    connect(screen,&QScreen::geometryChanged,panel,&QWidget::close);
    connect(screen,&QObject::destroyed,panel,&QWidget::close);
    connect(qApp,&QGuiApplication::primaryScreenChanged,panel,&QWidget::close);
    connect(panel,&ScrollPanel::output,this,[this,panel](QImage image,ScrollPanel::Action action){
        if(action==ScrollPanel::Pin || action==ScrollPanel::Edit){
            PinDocument doc;
            doc.base=doc.image=image;
            if(action==ScrollPanel::Edit){
                panel->hide();
                editLong(doc);
            }else if(pin(std::move(doc),{},true,true)){
                outcome="已创建长图贴图。";
                panel->accept();
            }else panel->resume("创建贴图失败，请重试");
            return;
        }
        if(action==ScrollPanel::Save){
            saver.choose(panel,image,[this,panel](PngSaver::Result result,QString error){
                if(scrolling!=panel)return;
                if(result==PngSaver::Result::Saved){
                    outcome="已保存长截图。";panel->accept();
                }else panel->resume(error.isEmpty()?QString():"保存失败，请重试");
            });
        }else if(!copy(image)){
            panel->resume("复制失败，请重试或保存");
        }else{
            saver.queueAutoSave(image);
            outcome=QString("已复制 %1 × %2 像素长截图。").arg(image.width()).arg(image.height());
            panel->accept();
        }
    });
    connect(panel,&QDialog::finished,this,[this,panel](int result){
        scrolling.clear();
        panel->deleteLater();
        finish(result==QDialog::Accepted?outcome:QString("已取消长截图。"));
    });
}

void CaptureSession::editLong(const PinDocument &document,PinWindow *window)
{
    auto *view=new Overlay(document.base);
    overlay=view;
    auto *host=new LongEditor(view,window?window->screen():QApplication::primaryScreen(),window!=nullptr);
    longEditor=host;
    bindPreferences(view,!window);
    const QPointer<PinWindow> target(window);
    if(window){
        connect(window,&QObject::destroyed,view,&QDialog::reject);
        window->hide();
    }
    auto pinDraft=[this,view]{
        auto *created=pin(view->pinDocument(),{},true,true);
        if(!created){view->resumeEditing("创建贴图失败");return;}
        outcome="已创建长图贴图。";
        view->accept();
    };
    connect(view,&Overlay::pinRequested,this,pinDraft);
    connect(view,&Overlay::doneRequested,this,[view,target,pinDraft]{
        if(!target){pinDraft();return;}
        auto next=view->pinDocument();
        if(next.image.isNull()){view->resumeEditing("合成失败，请重试");return;}
        target->commit(std::move(next));
        view->accept();
    });
    connect(view,&Overlay::copyRequested,this,[this,view,target]{
        auto image=view->selection();
        if(image.isNull() || !copy(image)){view->resumeEditing("复制失败，请重试");return;}
        if(target){view->resumeEditing("已复制长图");return;}
        saver.queueAutoSave(image);
        outcome="已复制长图。";
        view->accept();
    });
    connect(view,&Overlay::saveRequested,this,[this,view,target,host]{
        saver.choose(host,view->selection(),[this,view,target](PngSaver::Result result,QString error){
            if(overlay!=view)return;
            if(result==PngSaver::Result::Saved && !target){
                outcome="已保存长图。";view->accept();
            }else view->resumeEditing(result==PngSaver::Result::Saved?"已保存 PNG":error);
        });
    });
    connect(view,&QDialog::finished,this,[this,host,view,target](int result){
        if(overlay!=view)return;
        overlay.clear();longEditor.clear();
        host->deleteLater();
        if(scrolling){
            if(result==QDialog::Accepted)scrolling->accept();
            else {scrolling->resume();scrolling->show();}
        }else{
            active=false;
            if(target){target->show();target->raise();target->activateWindow();}
        }
    });
    host->openDocument(document);
}

void CaptureSession::finish(const QString &message, bool error)
{
    active = false;
    restorePins();
    emit completed(message, error);
}
