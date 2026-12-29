#include "Desktop.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QPixmap>
#include <QPainter>
#include <memory>
#include <type_traits>
#include <QScreen>
#include <QWidget>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>

namespace {
QImage capturePrimaryDib(QSize expected,QRect region={})
{
    int width = GetSystemMetrics(SM_CXSCREEN);
    int height = GetSystemMetrics(SM_CYSCREEN);
    // Fractional scaling rounds logical dimensions. A larger mismatch means
    // Windows and Qt disagree about the display; use Qt's own mapping instead.
    if (width <= 0 || height <= 0 || qAbs(expected.width()-width)>1 ||
        qAbs(expected.height()-height)>1) return {};

    if(!region.isNull()){
        if(!QRect(0,0,width,height).contains(region))return {};
        width=region.width();
        height=region.height();
    }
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
        ok = BitBlt(buffer, 0, 0, width, height, display, region.x(), region.y(), SRCCOPY | CAPTUREBLT)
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
    hideForCapture(window);
    syncHiddenWindows();
}

void Desktop::hideForCapture(QWidget &window)
{
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName()!="windows") { window.hide(); return; }
    // Suppress Windows' fade-out for this window only, before sampling the desktop.
    const BOOL disabled = TRUE;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(window.winId()),
                          DWMWA_TRANSITIONS_FORCEDISABLED, &disabled, sizeof(disabled));
#endif
    window.hide();
}

void Desktop::syncHiddenWindows()
{
    if (QGuiApplication::platformName()!="windows") return;
#ifdef Q_OS_WIN
    DwmFlush();
#endif
}

QImage Desktop::capture(QScreen *screen)
{
    if (!screen) return {};
#ifdef Q_OS_WIN
    if (screen == QGuiApplication::primaryScreen() && QGuiApplication::platformName() == "windows") {
        auto image = capturePrimaryDib(screen->size()*screen->devicePixelRatio());
        if (!image.isNull()) return image;
    }
#endif
    auto image = screen->grabWindow(0).toImage();
    image.setDevicePixelRatio(1);
    return image;
}

QImage Desktop::captureNativeRegion(QSize desktop,QRect pixels)
{
#ifdef Q_OS_WIN
    if(!pixels.isEmpty())return capturePrimaryDib(desktop,pixels);
#endif
    return {};
}

QImage Desktop::captureRegion(QScreen *screen,QRect pixels)
{
    if(!screen || pixels.isEmpty())return {};
#ifdef Q_OS_WIN
    if(screen==QGuiApplication::primaryScreen() && QGuiApplication::platformName()=="windows")
        return capturePrimaryDib(screen->size()*screen->devicePixelRatio(),pixels);
#endif
    return capture(screen).copy(pixels);
}

QList<WId> Desktop::stackingOrder()
{
    QList<WId> order;
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName()=="windows") {
        EnumWindows([](HWND window,LPARAM data)->BOOL {
            reinterpret_cast<QList<WId>*>(data)->append(reinterpret_cast<WId>(window));
            return TRUE;
        },reinterpret_cast<LPARAM>(&order));
    }
#endif
    return order;
}

#ifdef Q_OS_WIN
static void stampCursor(QImage &image,HCURSOR handle,POINT point)
{
    ICONINFO icon{};
    if (image.isNull() || !GetIconInfo(handle,&icon)) return;
    BITMAP shape{};
    GetObject(icon.hbmColor ? icon.hbmColor : icon.hbmMask,sizeof(shape),&shape);
    const QRect bounds(point.x-int(icon.xHotspot),
                       point.y-int(icon.yHotspot),
                       shape.bmWidth,icon.hbmColor ? shape.bmHeight : shape.bmHeight/2);
    if (icon.hbmMask) DeleteObject(icon.hbmMask);
    if (icon.hbmColor) DeleteObject(icon.hbmColor);
    const auto patch=bounds.intersected(image.rect());
    if (patch.isEmpty()) return;

    // Compose over the real background so monochrome XOR cursors also work.
    auto tile=image.copy(patch).convertToFormat(QImage::Format_RGB32);
    if (tile.isNull()) return;
    HDC dc=CreateCompatibleDC(nullptr);
    if (!dc) return;
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),tile.width(),-tile.height(),1,32,BI_RGB};
    void *bits=nullptr;
    auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    auto old=dib ? SelectObject(dc,dib) : nullptr;
    if (old && old!=HGDI_ERROR) {
        memcpy(bits,tile.constBits(),tile.sizeInBytes());
        if (DrawIconEx(dc,bounds.x()-patch.x(),bounds.y()-patch.y(),handle,
                       bounds.width(),bounds.height(),0,nullptr,DI_NORMAL) && GdiFlush()) {
            // GDI can leave the alpha byte unset even on an opaque desktop.
            auto *rgb=static_cast<quint32*>(bits);
            for (qsizetype i=0;i<tile.sizeInBytes()/4;++i) rgb[i]|=0xff000000u;
            memcpy(tile.bits(),bits,tile.sizeInBytes());
            QPainter painter(&image);
            painter.drawImage(patch.topLeft(),tile);
        }
        SelectObject(dc,old);
    }
    if (dib) DeleteObject(dib);
    DeleteDC(dc);
}
#endif

Desktop::PointerStamp Desktop::freezePointer()
{
#ifdef Q_OS_WIN
    CURSORINFO cursor{sizeof(CURSORINFO)};
    if (QGuiApplication::platformName()=="windows" && GetCursorInfo(&cursor)
        && (cursor.flags & CURSOR_SHOWING)) {
        auto handle=CopyIcon(cursor.hCursor);
        if (handle) {
            std::shared_ptr<std::remove_pointer_t<HICON>> owned(handle,DestroyIcon);
            return [owned,point=cursor.ptScreenPos](QImage &image){
                stampCursor(image,owned.get(),point);
            };
        }
    }
#endif
    return {};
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
