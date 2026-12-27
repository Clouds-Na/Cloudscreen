#include "CaptureSession.h"
#include "../ui/Overlay.h"
#include "../ui/PinWindow.h"
#include <QClipboard>
#include <QToolTip>
#include <QApplication>
#include <QScreen>

CaptureSession::CaptureSession(std::function<QImage(QScreen*)> grab,
                               std::function<bool(const QImage&)> write)
    : capture(std::move(grab)), copy(std::move(write))
{
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, &CaptureSession::takeSnapshot);
}

CaptureSession::~CaptureSession() { stop(); }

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
    while (!pins.isEmpty()) delete *pins.begin();
    active = false;
    if (overlay) {
        disconnect(overlay, nullptr, this, nullptr);
        delete overlay.data();
    }
}

bool CaptureSession::pinClipboard()
{
    if (active) return false;
    return pin(QApplication::clipboard()->image(),{},true);
}

bool CaptureSession::pin(QImage image,QPoint origin,bool center)
{
    auto *screen=QApplication::primaryScreen();
    if (!screen || image.isNull()) return false;
    image.setDevicePixelRatio(1);
    auto *window=new PinWindow(std::move(image));
    pins.insert(window);
    connect(window,&QObject::destroyed,this,[this,window]{pins.remove(window);});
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
    window->present(screen->availableGeometry(),origin,center);
    if (window->isVisible()) return true;
    delete window;
    return false;
}

void CaptureSession::takeSnapshot()
{
    auto *screen = QApplication::primaryScreen();
    QImage frame = screen ? capture(screen) : QImage();
    if (frame.isNull()) {
        finish("无法采集主屏，请检查显示器后重试。", true);
        return;
    }
    outcome.clear();
    overlay = new Overlay(std::move(frame),quickCopy);
    overlay->setScreen(screen);
    overlay->setGeometry(screen->geometry());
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
        if (!pin(overlay->selection(),overlay->selectionOrigin(),false)) {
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
    emit completed(message, error);
}
