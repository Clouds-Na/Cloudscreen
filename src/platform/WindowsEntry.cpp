#include "WindowsEntry.h"
#include <QCoreApplication>
#include <QWinEventNotifier>
#include <windows.h>

InstanceGuard::InstanceGuard(const QString &name)
{
    // A session-local auto-reset event is both the singleton lock and a wake-up signal.
    const auto eventName = ("Local\\" + name).toStdWString();
    handle = CreateEventW(nullptr, FALSE, FALSE, eventName.c_str());
    if (!handle) return;
    existing = GetLastError() == ERROR_ALREADY_EXISTS;
    if (existing) {
        SetEvent(handle);
        return;
    }
    notifier = new QWinEventNotifier(handle, this);
    connect(notifier, &QWinEventNotifier::activated, this, &InstanceGuard::launchedAgain);
}

InstanceGuard::~InstanceGuard()
{
    delete notifier;
    if (handle) CloseHandle(handle);
}

GlobalHotkey::~GlobalHotkey() { release(); }

namespace {
struct NativeKey { UINT mods=0, vk=0; };
NativeKey translate(const QKeySequence &seq)
{
    if (seq.count()!=1) return {};
    auto combo=seq[0];
    int k=combo.key();
    auto m=combo.keyboardModifiers();
    if (m & ~(Qt::ShiftModifier|Qt::ControlModifier|Qt::AltModifier)) return {};
    NativeKey key;
    if (m & Qt::ControlModifier) key.mods|=MOD_CONTROL;
    if (m & Qt::AltModifier) key.mods|=MOD_ALT;
    if (m & Qt::ShiftModifier) key.mods|=MOD_SHIFT;
    if (k>=Qt::Key_F1 && k<=Qt::Key_F24 && k!=Qt::Key_F12)
        key.vk=VK_F1+k-Qt::Key_F1;
    else if (key.mods & (MOD_CONTROL|MOD_ALT)) {
        if ((k>='A'&&k<='Z') || (k>='0'&&k<='9') || k==Qt::Key_Space) key.vk=k;
        else if (k==Qt::Key_Insert) key.vk=VK_INSERT;
        else if (k==Qt::Key_Home) key.vk=VK_HOME;
        else if (k==Qt::Key_End) key.vk=VK_END;
    }
    if (key.mods==MOD_ALT && key.vk==VK_F4) return {};
    return key;
}
}

QString GlobalHotkey::validate(const Shortcuts &keys)
{
    for(int i=0;i<ActionCount;++i){
        if(keys[i].isEmpty()) continue;
        if(!translate(keys[i]).vk)
            return "请用 Ctrl 或 Alt 搭配字母、数字、空格、Insert、Home、End，或用功能键。F12 和 Alt+F4 保留。";
        for(int j=0;j<i;++j) if(keys[i]==keys[j])return "快捷键重复："+keys[i].toString();
    }
    return {};
}

Shortcuts GlobalHotkey::active() const
{
    Shortcuts keys;
    for(const auto &entry:bindings) keys[entry.action]=entry.key;
    return keys;
}

int GlobalHotkey::idFor(Action action) const
{
    for(auto it=bindings.cbegin();it!=bindings.cend();++it)
        if(it->action==action)return it.key();
    return -1;
}

QString GlobalHotkey::bindAvailable(const Shortcuts &keys)
{
    return change(keys,[]{return QString();},true);
}

QString GlobalHotkey::replace(const Shortcuts &keys,const std::function<QString()> &persist)
{
    return change(keys,persist,false);
}

QString GlobalHotkey::change(const Shortcuts &keys,const std::function<QString()> &persist,bool partial)
{
    if(auto error=validate(keys);!error.isEmpty())return error;
    QMap<int,Binding> staged;
    QStringList issues;
    for(int i=0;i<ActionCount;++i){
        if(keys[i].isEmpty())continue;
        int id=-1;
        for(auto it=bindings.cbegin();it!=bindings.cend();++it)
            if(it->key==keys[i]) id=it.key();
        if(id<0){
            const auto key=translate(keys[i]);
            if(next>0xbfff)next=Id;
            while(bindings.contains(next)||staged.contains(next))
                next=next==0xbfff?Id:next+1;
            if(native && !RegisterHotKey(nullptr,next,key.mods|MOD_NOREPEAT,key.vk)){
                auto code=GetLastError();
                issues<<keys[i].toString()+(code==ERROR_HOTKEY_ALREADY_REGISTERED?
                    QString(" 已被占用"):QString(" 注册失败（%1）").arg(code));
                if(!partial)break;
                continue;
            }
            id=next++;
        }
        staged.insert(id,{keys[i],Action(i)});
    }
    const auto error=(!partial&&!issues.isEmpty())?issues.join("，"):persist();
    if(!error.isEmpty()){
        if(native)for(int id:staged.keys())if(!bindings.contains(id))UnregisterHotKey(nullptr,id);
        return error;
    }
    if(native && !filtering){
        QCoreApplication::instance()->installNativeEventFilter(this);
        filtering=true;
    }
    if(native)for(int id:bindings.keys())if(!staged.contains(id))UnregisterHotKey(nullptr,id);
    bindings=staged;
    return issues.join("，");
}

void GlobalHotkey::release()
{
    if(filtering) QCoreApplication::instance()->removeNativeEventFilter(this);
    filtering=false;
    if(native)for(int id:bindings.keys())UnregisterHotKey(nullptr,id);
    bindings.clear();
}

bool GlobalHotkey::nativeEventFilter(const QByteArray &,void *event,qintptr *)
{
    const auto *msg=static_cast<const MSG*>(event);
    if(msg->message!=WM_HOTKEY || msg->hwnd)return false;
    auto it=bindings.constFind(int(msg->wParam));
    if(it==bindings.cend())return false;
    const auto key=translate(it->key);
    if(HIWORD(msg->lParam)!=key.vk || (LOWORD(msg->lParam)&~MOD_NOREPEAT)!=key.mods)return false;
    emit requested(it->action);
    return true;
}
