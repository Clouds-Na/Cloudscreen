#ifdef _WIN32
#include <windows.h>
#include <uiautomationclient.h>
#include <wrl/client.h>
#endif
#include "WindowDetector.h"
#include <QCoreApplication>
#include <QDataStream>
#include <QProcess>
#include <QTimer>

namespace {
constexpr int limit=4096;
#ifdef Q_OS_WIN
using Microsoft::WRL::ComPtr;

struct Scan {
    int budget=8192;
    QList<QRect> boxes;
    QRect outer;
    bool hasContent=false;

    void visit(IUIAutomationElement *node,int depth)
    {
        --budget;
        RECT r{};
        if(SUCCEEDED(node->get_CachedBoundingRectangle(&r)) &&
           qint64(r.right)-r.left>=48 && qint64(r.bottom)-r.top>=24 &&
           r.left>=-100000 && r.top>=-100000 && r.right<=100000 && r.bottom<=100000){
            const QRect box(r.left,r.top,r.right-r.left,r.bottom-r.top);
            if(!depth)outer=box;
            else{
                boxes.append(box);
                // Browser chrome alone can expose dozens of duplicate panes
                // and small title controls before the document becomes ready.
                if(box.height()>=60 && (outer.width()-box.width()>40 ||
                    outer.height()-box.height()>140))hasContent=true;
            }
        }
        ComPtr<IUIAutomationElementArray> children;
        if(depth>=48 || budget<=0 || FAILED(node->GetCachedChildren(&children)) || !children)return;
        int count=0;
        children->get_Length(&count);
        for(int i=0;i<count && budget>0 && boxes.size()<limit;++i){
            ComPtr<IUIAutomationElement> child;
            if(SUCCEEDED(children->GetElement(i,&child)) && child)visit(child.Get(),depth+1);
        }
    }
};

// Some Chromium windows expose the document through a separate native
// client before it appears in the top-level accessibility tree.
static BOOL CALLBACK renderer(HWND child,LPARAM data)
{
    if(!IsWindowVisible(child))return TRUE;
    wchar_t name[80]{};
    GetClassNameW(child,name,80);
    if(wcscmp(name,L"Chrome_RenderWidgetHostHWND"))return TRUE;
    *reinterpret_cast<HWND*>(data)=child;
    return FALSE;
}

QList<QRect> scanWindow(HWND hwnd,DWORD pid)
{
    ComPtr<IUIAutomation> ui;
    ComPtr<IUIAutomationCacheRequest> cache;
    ComPtr<IUIAutomationCondition> raw;
    if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,
                               __uuidof(IUIAutomation),reinterpret_cast<void**>(ui.GetAddressOf()))) ||
       FAILED(ui->CreateCacheRequest(&cache)) || FAILED(ui->get_RawViewCondition(&raw)) ||
       FAILED(cache->put_TreeScope(TreeScope_Subtree)) || FAILED(cache->put_TreeFilter(raw.Get())) ||
       FAILED(cache->put_AutomationElementMode(AutomationElementMode_None)) ||
       FAILED(cache->AddProperty(UIA_BoundingRectanglePropertyId)) ||
       FAILED(cache->AddProperty(UIA_ControlTypePropertyId)))return {};

    // Chromium may initially expose only the native shell of the window.
    for(int attempt=0;attempt<3;++attempt){
        DWORD actual=0;
        if(!IsWindowVisible(hwnd) || IsIconic(hwnd) ||
           !GetWindowThreadProcessId(hwnd,&actual) || pid!=actual)return {};
        ComPtr<IUIAutomationElement> root;
        Scan scan;
        if(SUCCEEDED(ui->ElementFromHandleBuildCache(hwnd,cache.Get(),&root)) && root)
            scan.visit(root.Get(),0);
        if(!scan.hasContent && scan.budget>0 && scan.boxes.size()<limit){
            HWND child=nullptr;
            EnumChildWindows(hwnd,renderer,reinterpret_cast<LPARAM>(&child));
            ComPtr<IUIAutomationElement> client;
            if(child && SUCCEEDED(ui->ElementFromHandleBuildCache(child,cache.Get(),&client)) && client)
                scan.visit(client.Get(),1);
        }
        if(attempt==2 || scan.hasContent)return scan.boxes;
        Sleep(attempt?350:150);
    }
    return {};
}
#endif
}

// Run before QApplication, on a dedicated MTA. A slow external provider
// cannot hold up the overlay, application shutdown, or future captures.
int WindowDetector::runQuery(const char *handle,const char *pid)
{
#ifdef Q_OS_WIN
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
    auto result=scanWindow(HWND(quintptr(QByteArray(handle).toULongLong())),QByteArray(pid).toUInt());
    QByteArray bytes;
    QDataStream out(&bytes,QIODevice::WriteOnly);
    for(auto r:result)out<<r;
    DWORD written=0;
    bool ok=WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),bytes.constData(),DWORD(bytes.size()),&written,nullptr);
    CoUninitialize();
    return ok && written==bytes.size()?0:2;
#else
    return 1;
#endif
}

void WindowDetector::query(const Target &target,QObject *owner,Callback done)
{
    if(!unchanged(target)){done({});return;}
    auto process=new QProcess(QCoreApplication::instance());
    auto complete=[process,target,done=std::move(done)](bool ok){
        QList<QRect> boxes;
        if(ok && unchanged(target)){
            QDataStream in(process->readAllStandardOutput());
            while(!in.atEnd() && boxes.size()<limit){
                QRect box;
                in>>box;
                if(in.status()!=QDataStream::Ok)break;
                boxes<<box;
            }
        }
        done(std::move(boxes));
    };
    QObject::connect(process,&QProcess::finished,owner,[complete](int code,QProcess::ExitStatus status){
        complete(!code && status==QProcess::NormalExit);
    });
    QObject::connect(process,&QProcess::finished,process,&QObject::deleteLater);
    QObject::connect(process,&QProcess::errorOccurred,owner,[complete,process](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart){process->deleteLater();complete(false);}
    });
    QObject::connect(owner,&QObject::destroyed,process,&QProcess::kill);
    QTimer::singleShot(1400,process,&QProcess::kill);
    process->start(QCoreApplication::applicationFilePath(),{"--query-regions",
                   QString::number(target.handle),QString::number(target.pid)});
}
