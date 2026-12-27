#include "CaptureSession.h"
#include "../ui/TestWindow.h"
#include "../ui/Overlay.h"
#include <QApplication>
#include <QScreen>
#include <QTimer>

CaptureSession::CaptureSession(TestWindow &launcher, std::function<QImage(QScreen*)> grab,
                               std::function<bool(const QImage&)> write)
    : window(launcher), capture(std::move(grab)), copy(std::move(write))
{
    connect(&window.startButton, &QPushButton::clicked, this, &CaptureSession::start);
}

void CaptureSession::start()
{
    if (busy) return;
    busy = true;
    Desktop::hideLauncher(window);
    // Allow the desktop compositor to remove the launcher before taking a snapshot.
    QTimer::singleShot(160, this, [this] {
        auto *screen = QApplication::primaryScreen();
        QImage frame = screen ? capture(screen) : QImage();
        if (frame.isNull()) {
            finish("无法采集主屏，请检查显示器后重试。", true);
            return;
        }
        auto *overlay = new Overlay(std::move(frame));
        overlay->setScreen(screen);
        overlay->setGeometry(screen->geometry());
        connect(screen, &QScreen::geometryChanged, overlay, &QDialog::reject);
        connect(screen, &QObject::destroyed, overlay, &QDialog::reject);
        connect(overlay, &QDialog::finished, this, [this, overlay](int result) {
            overlay->deleteLater();
            if (result != QDialog::Accepted) {
                finish("已取消，剪贴板未更改。");
                return;
            }
            const auto image = overlay->selection();
            if (image.isNull() || !copy(image)) {
                finish("复制失败，请检查剪贴板后重试。", true);
                return;
            }
            finish(QString("已复制 %1 × %2 像素，可按 Ctrl+V 粘贴。")
                   .arg(image.width()).arg(image.height()));
        });
        overlay->showFullScreen();
        overlay->raise();
        overlay->activateWindow();
    });
}

void CaptureSession::finish(const QString &message, bool error)
{
    busy = false;
    window.status.setStyleSheet(error ? "color:#b13527;" : "");
    window.status.setText(message);
    window.show();
    window.raise();
    window.activateWindow();
    window.startButton.setFocus();
}
