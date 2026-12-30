#include "TrayController.h"
#include <QApplication>
#include <QLayout>
#include "../ui/AppIcon.h"
#include "../ui/EditorBar.h"
#include <QClipboard>
#include <QFileDialog>
#include <QImageReader>

TrayController::TrayController(CaptureSession &s,Settings *config)
    : session(s),prefs(config),hotkey(config?config->hotkeys:testKeys)
{
    session.setSettings(prefs);
    tray.setParent(this);
    tray.setIcon(appIcon());
    tray.setContextMenu(&menu);
    captureAction = menu.addAction("截图");
    quick = menu.addAction("快速截图 · 松手复制");
    quick->setObjectName("quick");
    connect(quick,&QAction::triggered,this,[this]{trigger(QuickCapture,true);});
    pin=menu.addAction("从剪贴板贴图");
    pin->setObjectName("pinClipboard");
    connect(pin,&QAction::triggered,this,[this]{trigger(PinClipboard,true);});
    auto split=menu.addMenu(EditorBar::splitIcon(),"图片分割");
    split->addAction("从剪贴板分割",this,[this]{
        if(!stopped && !session.busy())session.splitImage(QApplication::clipboard()->image());
    })->setObjectName("splitClipboard");
    split->addAction("打开本地图片…",this,[this]{
        if(stopped || session.busy() || QApplication::activeModalWidget())return;
        auto picker=new QFileDialog(nullptr,"选择要分割的图片",QString(),"图片 (*.png *.jpg *.jpeg *.bmp)");
        picker->setAttribute(Qt::WA_DeleteOnClose);
        picker->setFileMode(QFileDialog::ExistingFile);
        connect(picker,&QFileDialog::finished,this,[this,picker](int result){
            if(stopped || result!=QDialog::Accepted)return;
            QImageReader reader(picker->selectedFiles().value(0));
            reader.setAutoTransform(true);
            auto image=reader.read();
            if(image.isNull())notify("无法打开图片："+reader.errorString(),true);
            else session.splitImage(std::move(image));
        });
        picker->open();
    })->setObjectName("splitFile");
    togglePins=menu.addAction("隐藏全部贴图");
    togglePins->setObjectName("togglePins");
    connect(togglePins,&QAction::triggered,this,[this]{trigger(TogglePins,true);});
    auto *restore=menu.addAction("关闭所有贴图的鼠标穿透");
    restore->setObjectName("restorePinInput");
    restore->setVisible(session.hasThroughPins());
    connect(restore,&QAction::triggered,&session,&CaptureSession::restoreInput);
    connect(&session,&CaptureSession::pinsChanged,this,[this,restore]{
        restore->setVisible(session.hasThroughPins());
        refreshMenu();
    });
    connect(&session,&CaptureSession::outputWarning,this,[this](QString message){notify(message,true);});
    retryAction = menu.addAction("重试未注册的快捷键");
    menu.addSeparator();
    auto showSettings=[this](int page){
        if (stopped || session.busy()) return;
        if (!settings) settings=std::make_unique<SettingsWindow>(prefs);
        settings->openPage(page);
    };
    preferencesAction=menu.addAction(SettingsWindow::iconFor(0),"设置…");
    preferencesAction->setObjectName("settings");
    connect(preferencesAction,&QAction::triggered,this,[showSettings]{showSettings(0);});
    auto *about=menu.addAction(SettingsWindow::iconFor(SettingsWindow::About),"关于 Cloudscreen");
    about->setObjectName("about");
    connect(about,&QAction::triggered,this,[showSettings]{showSettings(SettingsWindow::About);});
    menu.addSeparator();
    auto *quit = menu.addAction("退出 Cloudscreen");
    captureAction->setObjectName("capture");
    retryAction->setObjectName("retry");
    quit->setObjectName("quit");
    connect(quit, &QAction::triggered, qApp, &QApplication::quit);
    connect(captureAction, &QAction::triggered, this, [this]{ trigger(EditCapture,true); });
    connect(retryAction, &QAction::triggered, this, [this]{ updateHotkey(); });
    connect(&tray, &QSystemTrayIcon::activated, this, [this](auto reason) {
        if (reason == QSystemTrayIcon::Trigger) trigger(prefs?prefs->get().trayClick:DefaultCapture,true);
    });
    connect(&hotkey,&GlobalHotkey::requested,this,[this](Action action){
        if(settings && settings->recordShortcut(hotkey.active()[action]))return;
        trigger(action,false);
    });
    if(prefs){
        connect(prefs,&Settings::changed,this,&TrayController::refreshMenu);
        connect(prefs,&Settings::failure,this,[this](QString message){notify(message,true);});
    }
    connect(&session, &CaptureSession::completed, this, [this](const QString &text, bool error) {
        if (stopped) return;
        if (fallback) {
            fallback->status.setStyleSheet(error ? "color:#b13527;" : "");
            fallback->status.setText(text);
            fallback->show();
            fallback->raise();
            fallback->activateWindow();
        } else if (error) notify(text, true);
    });
    connect(qApp, &QCoreApplication::aboutToQuit, this, &TrayController::shutdown);
}

TrayController::~TrayController() { shutdown(); }

void TrayController::start(bool trayAvailable)
{
    usingTray = trayAvailable;
    qApp->setQuitOnLastWindowClosed(!usingTray);
    if (!usingTray) {
        fallback = std::make_unique<TestWindow>();
        fallback->setWindowIcon(tray.icon());
        connect(&fallback->startButton, &QPushButton::clicked, this, [this]{ trigger(DefaultCapture,false); });
        fallback->status.setText("系统托盘不可用，请使用窗口截图。");
        auto *button=new QPushButton("设置…");
        fallback->layout()->addWidget(button);
        auto *restore=new QPushButton("关闭贴图鼠标穿透");
        fallback->layout()->addWidget(restore);
        restore->setVisible(session.hasThroughPins());
        connect(&session,&CaptureSession::pinsChanged,restore,[this,restore]{restore->setVisible(session.hasThroughPins());});
        connect(restore,&QPushButton::clicked,&session,&CaptureSession::restoreInput);
        connect(button,&QPushButton::clicked,preferencesAction,&QAction::trigger);
        fallback->show();
        if(prefs)updateHotkey();
        return;
    }
    tray.show();
    if(prefs && !prefs->loadWarning().isEmpty())notify(prefs->loadWarning(),true);
    updateHotkey();
}

void TrayController::updateHotkey()
{
    auto error=prefs?prefs->retry():hotkey.bindAvailable(Shortcuts{QKeySequence("Ctrl+Alt+A")});
    refreshMenu();
    if(!error.isEmpty()){
        tray.setToolTip("Cloudscreen · "+error);
        notify(error+"。仍可从托盘操作。",true);
    }
}

void TrayController::refreshMenu()
{
    const bool fast=prefs && prefs->get().quick;
    const auto keys=hotkey.active();
    auto display=[&](QString label,Action action){
        QStringList shortcuts;
        if(action==(fast?QuickCapture:EditCapture) && !keys[DefaultCapture].isEmpty())
            shortcuts<<keys[DefaultCapture].toString();
        if(!keys[action].isEmpty())shortcuts<<keys[action].toString();
        return shortcuts.isEmpty()?label:label+"\t"+shortcuts.join(" / ");
    };
    captureAction->setText(display("截图并编辑",EditCapture));
    quick->setText(display("快速截图 · 松手复制",QuickCapture));
    pin->setText(display("从剪贴板贴图",PinClipboard));
    togglePins->setText(display(session.pinsHidden()?"恢复隐藏的贴图":"隐藏全部贴图",TogglePins));
    auto wanted=prefs?prefs->get().keys:Shortcuts{QKeySequence("Ctrl+Alt+A")};
    retryAction->setVisible(wanted!=keys);
    auto mode=fast?QString("快速截图"):QString("截图并编辑");
    auto left=prefs?prefs->get().trayClick:DefaultCapture;
    QString leftText=left==DefaultCapture?mode:(left==QuickCapture?"快速截图":"截图并编辑");
    auto tip="Cloudscreen · 左键"+leftText+"，右键打开菜单";
    if(!keys[DefaultCapture].isEmpty())tip+="\n"+keys[DefaultCapture].toString()+" · "+mode;
    tray.setToolTip(tip);
    if(fallback)fallback->startButton.setText(mode);
}

void TrayController::trigger(Action action,bool fromTray)
{
    if(stopped || session.busy() || QApplication::activeModalWidget())return;
    if(action==TogglePins){session.togglePins();return;}
    if(action==PinClipboard){
        if(!session.pinClipboard())notify("未读到图片，请先复制图片再试。",true);
        return;
    }
    request(fromTray,action==QuickCapture || (action==DefaultCapture && prefs && prefs->get().quick));
}

void TrayController::request(bool fromTray, bool quick)
{
    if (stopped || session.busy()) return;
    const bool closeMenu = fromTray || menu.isVisible();
    if (menu.isVisible()) menu.hide();
    if (fallback) Desktop::hideLauncher(*fallback);
    session.start(fallback ? 160 : (closeMenu ? CaptureSession::MenuDelayMs : 0),quick);
}

void TrayController::notify(const QString &text, bool warning)
{
    if(fallback){fallback->status.setText(text);return;}
    tray.showMessage("Cloudscreen", text, warning ? QSystemTrayIcon::Warning
                                            : QSystemTrayIcon::Information, 3000);
}

void TrayController::remind()
{
    if (stopped || session.busy()) return;
    if (usingTray) notify("已在后台运行。左键截图，右键退出。\n" + tray.toolTip(), false);
    else {
        fallback->showNormal();
        fallback->raise();
        fallback->activateWindow();
    }
}

bool TrayController::ready() const
{
    return usingTray ? tray.isVisible() && !tray.icon().isNull() : fallback && fallback->isVisible();
}

void TrayController::shutdown()
{
    if (stopped) return;
    stopped = true;
    hotkey.release();
    session.stop();
    menu.hide();
    tray.hide();
    if (settings) settings->hide();
    if (fallback) fallback->hide();
}
