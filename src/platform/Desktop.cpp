#include "Desktop.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QPixmap>
#include <QScreen>
#include <QWidget>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

void Desktop::hideLauncher(QWidget &window)
{
#ifdef Q_OS_WIN
    // Suppress Windows' fade-out for this window only, before sampling the desktop.
    const BOOL disabled = TRUE;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(window.winId()),
                          DWMWA_TRANSITIONS_FORCEDISABLED, &disabled, sizeof(disabled));
#endif
    window.hide();
#ifdef Q_OS_WIN
    DwmFlush();
#endif
}

QImage Desktop::capture(QScreen *screen)
{
    if (!screen) return {};
    auto image = screen->grabWindow(0).toImage();
    image.setDevicePixelRatio(1);
    return image;
}

bool Desktop::copy(const QImage &image)
{
    if (image.isNull()) return false;
    auto *clipboard = QGuiApplication::clipboard();
    if (!clipboard) return false;
    auto *data = new QMimeData;
    data->setImageData(image);
    clipboard->setMimeData(data);
    return clipboard->ownsClipboard() || clipboard->mimeData() == data;
}
