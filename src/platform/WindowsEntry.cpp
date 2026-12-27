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

bool GlobalHotkey::bind()
{
    if (registered) return true;
    registered = RegisterHotKey(nullptr, Id, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'J');
    error = registered ? 0 : GetLastError();
    if (registered) QCoreApplication::instance()->installNativeEventFilter(this);
    return registered;
}

void GlobalHotkey::release()
{
    if (!registered) return;
    QCoreApplication::instance()->removeNativeEventFilter(this);
    UnregisterHotKey(nullptr, Id);
    registered = false;
}

QString GlobalHotkey::description() const
{
    if (registered) return "Ctrl+Alt+J";
    if (error == ERROR_HOTKEY_ALREADY_REGISTERED) return "Ctrl+Alt+J 已被占用";
    return QString("Ctrl+Alt+J 注册失败（%1）").arg(error);
}

bool GlobalHotkey::nativeEventFilter(const QByteArray &, void *event, qintptr *)
{
    const auto *msg = static_cast<const MSG*>(event);
    if (!registered || msg->message != WM_HOTKEY || msg->wParam != Id || msg->hwnd)
        return false;
    emit requested();
    return true;
}
