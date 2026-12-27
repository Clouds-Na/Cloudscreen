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

namespace {
QImage capturePrimaryDib(const QScreen &screen)
{
    const int width = GetSystemMetrics(SM_CXSCREEN);
    const int height = GetSystemMetrics(SM_CYSCREEN);
    const auto expected = screen.size() * screen.devicePixelRatio();
    // Fractional scaling rounds logical dimensions. A larger mismatch means
    // Windows and Qt disagree about the display; use Qt's own mapping instead.
    if (width <= 0 || height <= 0 || qAbs(expected.width()-width)>1 ||
        qAbs(expected.height()-height)>1) return {};

    BITMAPINFO info{};
    auto &header = info.bmiHeader;
    header.biSize = sizeof(header);
    header.biWidth = width;
    header.biHeight = -height; // top-down, matching QImage scanline order
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    HDC display = GetDC(nullptr);
    if (!display) return {};
    HDC buffer = CreateCompatibleDC(display);
    void *pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(display, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    HGDIOBJ old = buffer && bitmap ? SelectObject(buffer, bitmap) : nullptr;
    bool ok = false;
    if (old && old != HGDI_ERROR) {
        ok = BitBlt(buffer, 0, 0, width, height, display, 0, 0, SRCCOPY | CAPTUREBLT)
             && GdiFlush();
        SelectObject(buffer, old);
    }
    if (buffer) DeleteDC(buffer);
    ReleaseDC(nullptr, display);
    if (!ok || !pixels) {
        if (bitmap) DeleteObject(bitmap);
        return {};
    }

    // GDI's fourth byte is undefined. Make the image opaque before Qt paints
    // or copies it. The last QImage reference owns the native allocation.
    auto *rgb = static_cast<quint32*>(pixels);
    for (qsizetype i = 0; i < qsizetype(width)*height; ++i) rgb[i] |= 0xff000000u;
    QImage result(static_cast<uchar*>(pixels), width, height, QImage::Format_RGB32,
                  [](void *handle){ DeleteObject(handle); }, bitmap);
    if (result.isNull()) DeleteObject(bitmap);
    return result;
}
}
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
#ifdef Q_OS_WIN
    if (screen == QGuiApplication::primaryScreen() && QGuiApplication::platformName() == "windows") {
        auto image = capturePrimaryDib(*screen);
        if (!image.isNull()) return image;
    }
#endif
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
