#include <windows.h>
#include <cstdio>
#ifdef PROBE
#include <initguid.h>
#include <uiautomationclient.h>
static IUIAutomation *ui;
static IUIAutomationCacheRequest *request;
static double timeMs(){
    LARGE_INTEGER t,f; QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);
    return t.QuadPart*1000./f.QuadPart;
}
struct Region{RECT box; int type;};
static Region regions[8192];
static int count;
static void visit(IUIAutomationElement *node,RECT bounds,int depth){
    RECT r{},b{};int type=0;
    node->get_CachedBoundingRectangle(&r);node->get_CachedControlType(&type);
    if(depth && IntersectRect(&b,&bounds,&r) && b.right-b.left>=90 && b.bottom-b.top>=60 &&
       !EqualRect(&b,&bounds)){
        int k=0;while(k<count&&!EqualRect(&regions[k].box,&b))++k;
        if(k==count && count<8192)regions[count++]={b,type};
    }
    IUIAutomationElementArray *kids=nullptr;
    if(depth<48 && SUCCEEDED(node->GetCachedChildren(&kids)) && kids){
        int n=0;kids->get_Length(&n);
        for(int i=0;i<n;++i){
            IUIAutomationElement *kid=nullptr;
            if(SUCCEEDED(kids->GetElement(i,&kid))&&kid){visit(kid,bounds,depth+1);kid->Release();}
        }
        kids->Release();
    }
}
static BOOL CALLBACK check(HWND w, LPARAM target){
    DWORD pid=0;GetWindowThreadProcessId(w,&pid);
    if(pid!=target)return TRUE;
    if(!IsWindowVisible(w))return TRUE;
    RECT r;GetWindowRect(w,&r);
    int width=r.right-r.left,height=r.bottom-r.top;
    printf("pid=%lu %dx%d minimized=%d ",pid,width,height,!!IsIconic(w));fflush(stdout);
    if(IsIconic(w)||width<300||height<200){puts("");return TRUE;}
    for(int i=0;i<5;++i){
        count=0;double t=timeMs();
        IUIAutomationElement *root=nullptr;
        HRESULT hr=ui->ElementFromHandleBuildCache(w,request,&root);
        if(!root){printf("err=%lx ",hr);break;}
        visit(root,r,0);root->Release();
        printf("%.1fms/%d ",timeMs()-t,count);fflush(stdout);
        if(i==0)Sleep(500);
    }
    int hit=0,multi=0;
    for(int x=1;x<10;x++)for(int y=1;y<10;y++){
        POINT p{r.left+width*x/10,r.top+height*y/10};int n=0;
        for(int j=0;j<count;j++)n+=!!PtInRect(&regions[j].box,p);
        hit+=n>0;multi+=n>1;
    }
    printf("hit=%d multi=%d/81\n",hit,multi);
    for(int i=0;i<count&&i<16;i++){
        auto b=regions[i].box;
        printf("%d:%ldx%ld ",regions[i].type,b.right-b.left,b.bottom-b.top);
    }
    puts("");

    return TRUE;
}
#endif
int main(int argc,char **argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#ifdef PROBE
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    double t=timeMs();
    if(FAILED(CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_IUIAutomation,(void**)&ui)))return 1;
    if(FAILED(ui->CreateCacheRequest(&request)))return 2;
    request->put_TreeScope(TreeScope_Subtree);
    IUIAutomationCondition *raw=nullptr;
    ui->get_RawViewCondition(&raw);
    if(raw){request->put_TreeFilter(raw);raw->Release();}
    request->put_AutomationElementMode(AutomationElementMode_None);
    request->AddProperty(UIA_BoundingRectanglePropertyId);
    request->AddProperty(UIA_ControlTypePropertyId);
    printf("init %.1fms\n",timeMs()-t);
    for(int i=1;i<argc;i++)EnumWindows(check,atoi(argv[i]));
    request->Release();ui->Release();CoUninitialize();
#endif
}
