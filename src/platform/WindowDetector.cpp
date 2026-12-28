#include "WindowDetector.h"
#include <QGuiApplication>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>

namespace {
struct Snapshot { QRect screen; QList<QRect> windows; };

BOOL CALLBACK collect(HWND w, LPARAM data)
{
    if (!IsWindowVisible(w) || IsIconic(w) || w==GetShellWindow() ||
        (GetWindowLongPtr(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT)) return TRUE;
    wchar_t name[128]={};
    GetClassNameW(w,name,128);
    if (!wcscmp(name,L"WorkerW") || !wcscmp(name,L"Progman") ||
        !wcscmp(name,L"tooltips_class32")) return TRUE;
    DWORD cloaked=0;
    DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof cloaked);
    if (cloaked) return TRUE;
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))
        && !GetWindowRect(w,&r)) return TRUE;
    auto &s=*reinterpret_cast<Snapshot*>(data);
    QRect bounds=QRect(r.left,r.top,r.right-r.left,r.bottom-r.top).intersected(s.screen);
    if (!bounds.isEmpty()) s.windows.append(bounds);
    return TRUE;
}
}
#endif

QList<QRect> WindowDetector::snapshot(QSize pixels)
{
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName()=="windows") {
        Snapshot s{QRect(QPoint(),pixels),{}};
        EnumWindows(collect,reinterpret_cast<LPARAM>(&s));
        return s.windows;
    }
#endif
    return {};
}
