#include "WindowDetector.h"
#include <QGuiApplication>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>

namespace {
struct Snapshot { QRect screen; QList<WindowDetector::Target> windows; };

QRect frame(HWND w)
{
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))
        && !GetWindowRect(w,&r)) return {};
    return {r.left,r.top,r.right-r.left,r.bottom-r.top};
}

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
    auto &s=*reinterpret_cast<Snapshot*>(data);
    const QRect full=frame(w);
    const auto bounds=full.intersected(s.screen);
    DWORD pid=0;
    if (!bounds.isEmpty() && GetWindowThreadProcessId(w,&pid))
        s.windows.append({bounds,quintptr(w),quint32(pid),full});
    return TRUE;
}
}
#endif

QList<WindowDetector::Target> WindowDetector::snapshot(QSize pixels)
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

bool WindowDetector::unchanged(const Target &window)
{
#ifdef Q_OS_WIN
    HWND w=HWND(window.handle);
    DWORD pid=0;
    return IsWindowVisible(w) && !IsIconic(w) && GetWindowThreadProcessId(w,&pid)
        && pid==window.pid && frame(w)==window.full;
#else
    return false;
#endif
}

QString WindowDetector::appName(const Target &window)
{
#ifdef Q_OS_WIN
    if(auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,window.pid)){
        wchar_t path[1024];
        DWORD length=1024;
        bool ok=QueryFullProcessImageNameW(process,0,path,&length);
        CloseHandle(process);
        if(ok){
            auto name=QString::fromWCharArray(path,length).section('\\',-1);
            if(name.endsWith(".exe",Qt::CaseInsensitive))name.chop(4);
            return name;
        }
    }
#endif
    return {};
}
