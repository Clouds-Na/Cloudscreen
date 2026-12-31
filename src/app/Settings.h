#pragma once
#include "../platform/WindowsEntry.h"
#include "../platform/LoginStart.h"
#include <QColor>
#include <QJsonObject>

struct Preferences {
    bool quick=false;
    bool screenWidth=false, allowThrough=false, rightRestore=true;
    Action trayClick=DefaultCapture;
    bool showDimensions=true;
    bool includeCursor=false;
    bool hidePins=false;
    bool detectWindows=true;
    bool snapEdges=true;
    bool guides=false;
    bool magnifier=false;
    bool doubleCopy=true;
    int shadeTransparency=50;
    bool rememberTool=false;
    QString lastTool;
    QColor defaultColor=QColor("#eb414e");
    int mosaic=16;
    int pinOpacity=100, zoomStep=20;
    bool doubleClickCopies=false, doubleClickEdits=false;
    bool autoSave=false,copyAfterSave=false;
    bool rememberColor=true, rememberWidth=true, rememberSize=true, rememberFolder=true;
    QColor color=QColor("#eb414e");
    int width=4, fontSize=28;
    QString folder,lastFolder;
    Shortcuts keys={QKeySequence("Ctrl+Alt+A"),{},{},QKeySequence("Ctrl+Alt+K")};
};

class Settings final : public QObject {
    Q_OBJECT
public:
    explicit Settings(QString path,QString startupFixture={},
                      GlobalHotkey::Backend backend=GlobalHotkey::Backend::Windows);
    const Preferences &get() const {return current;}
    static QString defaultPath();
    QString fileName() const {return file;}
    QString loadWarning() const {return warning;}
    QString apply(Preferences next,bool reset=false);
    QString setStartup(bool enabled);
    QString retry();
    void savedIn(QString directory);
    void remember(QColor ink,int width,int size);
    void rememberTool(QString name);
    QString defaultDirectory() const;
    QString initialDirectory() const;
    static bool writableDirectory(const QString &path);
    LoginStart login;
    GlobalHotkey hotkeys;
signals:
    void changed();
    void failure(QString error);
private:
    void load();
    QString write(const Preferences &next);
    Preferences current;
    QString file,warning,blocked;
    QJsonObject original;
};
