#include "CaptureSession.h"
#include "../ui/Overlay.h"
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
    active = false;
    if (overlay) {
        disconnect(overlay, nullptr, this, nullptr);
        delete overlay.data();
    }
}

void CaptureSession::takeSnapshot()
{
    auto *screen = QApplication::primaryScreen();
    QImage frame = screen ? capture(screen) : QImage();
    if (frame.isNull()) {
        finish("无法采集主屏，请检查显示器后重试。", true);
        return;
    }
    overlay = new Overlay(std::move(frame),quickCopy);
    overlay->setScreen(screen);
    overlay->setGeometry(screen->geometry());
    connect(screen, &QScreen::geometryChanged, overlay, &QDialog::reject);
    connect(screen, &QObject::destroyed, overlay, &QDialog::reject);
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
