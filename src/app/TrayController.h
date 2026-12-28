#pragma once
#include "../platform/WindowsEntry.h"
#include "../ui/TestWindow.h"
#include "../ui/SettingsWindow.h"
#include "CaptureSession.h"
#include "Settings.h"
#include <QMenu>
#include <QSystemTrayIcon>
#include <memory>

class TrayController final : public QObject {
public:
    explicit TrayController(CaptureSession &session,Settings *prefs=nullptr);
    ~TrayController() override;
    void start(bool trayAvailable);
    void remind();
    void shutdown();
    bool ready() const;
private:
    void request(bool fromTray, bool quick = false);
    void updateHotkey();
    void refreshMenu();
    void trigger(Action action,bool fromTray);
    void notify(const QString &text, bool warning);
    CaptureSession &session;
    Settings *prefs;
    GlobalHotkey testKeys;
    GlobalHotkey &hotkey;
    QMenu menu;
    QSystemTrayIcon tray;
    std::unique_ptr<TestWindow> fallback;
    std::unique_ptr<SettingsWindow> settings;
    QAction *captureAction;
    QAction *preferencesAction;
    QAction *quick;
    QAction *pin;
    QAction *togglePins;
    QAction *retryAction;
    bool usingTray = false;
    bool stopped = false;
};
