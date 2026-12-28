#include "app/TrayController.h"
#include <QtWidgets>
#include <QtTest/QTest>
#include <cstdio>

#define CHECK(x) do{if(!(x)){fprintf(stderr,"Check failed, line %d: %s\n",__LINE__,#x);return 1;}}while(false)

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const bool preview=app.arguments().contains("--preview");
    CHECK(preview || app.platformName()=="offscreen");
    CaptureSession session;
    TrayController tray(session);
    auto *menu=tray.findChild<QSystemTrayIcon*>()->contextMenu();
    auto *settings=menu->findChild<QAction*>("settings");
    auto *about=menu->findChild<QAction*>("about");
    CHECK(settings && about);
    settings->trigger();
    QWidget *window=nullptr;
    for(auto *w:app.topLevelWidgets()) if(w->objectName()=="settingsWindow")window=w;
    CHECK(window && window->isVisible());
    auto icon=tray.findChild<QSystemTrayIcon*>()->icon();
    for(int size:{16,20,24,32,40,48,64,96,128,256}) {
        CHECK(icon.availableSizes().contains(QSize(size,size)));
        CHECK(window->windowIcon().availableSizes().contains(QSize(size,size)));
    }
    auto *nav=window->findChild<QButtonGroup*>();
    auto *stack=window->findChild<QStackedWidget*>();
    CHECK(nav && stack && stack->count()==SettingsWindow::PageCount);
    for(int i=0;i<SettingsWindow::PageCount;++i){
        nav->button(i)->click();
        QTest::qWait(35);
        CHECK(stack->currentIndex()==i);
        if(preview)CHECK(window->grab().save(QString("settings-%1.png").arg(i)));
    }
    nav->button(0)->click();
    auto *quick=window->findChild<QAbstractButton*>("quickMode");
    auto *startup=window->findChild<QAbstractButton*>("startup");
    CHECK(quick && startup && !quick->isChecked() && !startup->isChecked());
    quick->click();startup->click();
    CHECK(quick->isChecked() && startup->isChecked());
    nav->button(1)->click();
    auto keys=window->findChildren<QKeySequenceEdit*>();
    CHECK(keys.size()==ActionCount);
    QTest::keyClick(keys[1],Qt::Key_B,Qt::ControlModifier);
    CHECK(keys[1]->keySequence()==QKeySequence("Ctrl+B"));
    keys[1]->setKeySequence(keys[0]->keySequence());
    auto *warning=window->findChild<QLabel*>("conflict");
    CHECK(warning && !warning->isHidden());
    nav->button(0)->click();
    for(auto *button:window->findChildren<QPushButton*>())
        if(button->text()=="恢复全部默认设置")button->click();
    CHECK(!quick->isChecked() && !startup->isChecked() && warning->isHidden());
    window->close();
    about->trigger();
    CHECK(stack->currentIndex()==SettingsWindow::About && window->isVisible());
    tray.shutdown();
    CHECK(!window->isVisible());
    puts("Settings preview OK");
    return 0;
}
