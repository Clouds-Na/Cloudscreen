#pragma once
#include <QWidget>
#include <QIcon>
#include <functional>
class Settings;
class QStackedWidget;
class QButtonGroup;

class SettingsWindow final : public QWidget {
public:
    enum Page { General, Keys, Capture, Marks, Pins, Storage, About, PageCount };
    explicit SettingsWindow(Settings *prefs=nullptr);
    bool recordShortcut(const QKeySequence &key);
    void openPage(int index);
    static QIcon iconFor(int index);
private:
    void changeEvent(QEvent *event) override;
    std::function<void()> reload;
    std::function<void()> refreshLogin;
    bool syncing=false;
    QStackedWidget *pages;
    QButtonGroup *nav;
};
