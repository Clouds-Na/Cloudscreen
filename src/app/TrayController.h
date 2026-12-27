#pragma once
#include "../platform/WindowsEntry.h"
#include "../ui/TestWindow.h"
#include "CaptureSession.h"
#include <QMenu>
#include <QSystemTrayIcon>

class TrayController final : public QObject {
public:
    explicit TrayController(CaptureSession &session);
    ~TrayController() override;
    void start(bool trayAvailable);
    void remind();
    void shutdown();
    bool ready() const;
private:
    void request(bool fromTray);
    void updateHotkey();
    void notify(const QString &text, bool warning);
    CaptureSession &session;
    GlobalHotkey hotkey;
    QMenu menu;
    QSystemTrayIcon tray;
    TestWindow fallback;
    QAction *captureAction;
    QAction *retryAction;
    bool usingTray = false;
    bool stopped = false;
};
