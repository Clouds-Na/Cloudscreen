#include "Settings.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace {
const char *names[]={"default","edit","quick","pin","togglePins"};
static_assert(std::size(names)==ActionCount);
const QStringList tools={"rect","ellipse","line","arrow","mosaic","text","pen","eraser"};
QColor readColor(const QJsonValue &value,QColor fallback)
{
    QColor c(value.toString());
    return c.isValid() && c.alpha()==255?c:fallback;
}
}

Settings::Settings(QString path,QString startupFixture,GlobalHotkey::Backend backend)
    :login(startupFixture),hotkeys(backend),file(path)
{
    load();
}

QString Settings::defaultPath()
{
    const auto portable=QCoreApplication::applicationDirPath()+"/settings.json";
    if(QFileInfo::exists(portable))return portable;
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)+"/C_Screen/settings.json";
}

void Settings::load()
{
    QFile f(file);
    if(!f.exists())return;
    if(!f.open(QIODevice::ReadOnly)){
        warning=blocked="无法读取配置："+f.errorString();
        return;
    }
    const auto json=QJsonDocument::fromJson(f.readAll());
    f.close();
    if(!json.isObject()){
        const auto backup=file+".broken-"+QDateTime::currentDateTimeUtc().toString("yyyyMMddHHmmsszzz");
        if(f.rename(backup)) warning="配置损坏，已备份原文件并使用默认设置。";
        else warning=blocked="配置损坏，无法备份，当前只读。";
        return;
    }
    original=json.object();
    if(original.value("version").toInt(1)>1){
        warning=blocked="配置来自更高版本，保留原文件，当前只读。";
        return;
    }
    auto &p=current;
    p.quick=original.value("quick").toBool(false);
    const auto left=original.value("trayClick").toString();
    if(left=="quick")p.trayClick=QuickCapture;
    if(left=="edit")p.trayClick=EditCapture;
    const auto capture=original.value("capture").toObject();
    p.showDimensions=capture.value("showDimensions").toBool(true);
    p.includeCursor=capture.value("includeCursor").toBool(false);
    p.hidePins=capture.value("hidePins").toBool(false);
    p.detectWindows=capture.value("detectWindows").toBool(true);
    p.snapEdges=capture.value("snapEdges").toBool(true);
    p.guides=capture.value("guides").toBool(false);
    p.magnifier=capture.value("magnifier").toBool(false);
    p.doubleCopy=capture.value("doubleCopy").toBool(true);
    p.shadeTransparency=qBound(0,capture.value("shadeTransparency").toInt(50),100);
    const auto pin=original.value("pin").toObject();
    p.allowThrough=pin.value("allowThrough").toBool(false);
    p.rightRestore=pin.value("rightRestore").toBool(true);
    p.pinOpacity=qBound(10,pin.value("opacity").toInt(100),100);
    int step=pin.value("zoomStep").toInt();
    if(QList<int>{5,10,15,20,25,50}.contains(step))p.zoomStep=step;
    p.doubleClickEdits=pin.value("doubleClickEdits").toBool(false);
    p.doubleClickCopies=!p.doubleClickEdits && pin.value("doubleClickCopies").toBool(false);
    const auto style=original.value("annotation").toObject();
    p.screenWidth=style.value("screenWidth").toBool(false);
    p.rememberTool=style.value("rememberTool").toBool(false);
    auto tool=style.value("lastTool").toString();
    if(p.rememberTool && tools.contains(tool))p.lastTool=tool;
    p.defaultColor=readColor(style.value("defaultColor"),p.defaultColor);
    int mosaic=style.value("mosaic").toInt();
    if(QList<int>{8,16,32}.contains(mosaic))p.mosaic=mosaic;
    p.rememberColor=style.value("rememberColor").toBool(true);
    p.rememberWidth=style.value("rememberWidth").toBool(true);
    p.rememberSize=style.value("rememberSize").toBool(true);
    p.color=p.rememberColor?readColor(style.value("color"),p.defaultColor):p.defaultColor;
    int w=style.value("width").toInt(),s=style.value("fontSize").toInt();
    if(p.rememberWidth && QList<int>{2,4,7}.contains(w))p.width=w;
    if(p.rememberSize && QList<int>{18,28,42}.contains(s))p.fontSize=s;
    auto storage=original.value("storage").toObject();
    p.autoSave=storage.value("autoSave").toBool(false);
    p.copyAfterSave=storage.value("copyAfterSave").toBool(false);
    p.rememberFolder=storage.value("remember").toBool(true);
    p.folder=storage.value("folder").toString();
    if(p.rememberFolder)p.lastFolder=storage.value("last").toString();
    auto keys=original.value("hotkeys").toObject();
    for(int i=0;i<ActionCount;i++){
        const auto value=keys.value(names[i]);
        if(!value.isString())continue;
        auto text=value.toString();
        auto key=QKeySequence::fromString(text,QKeySequence::PortableText);
        if(!text.isEmpty() && key.isEmpty()){warning="已忽略无效快捷键";continue;}
        p.keys[i]=key;
    }
    if(!GlobalHotkey::validate(p.keys).isEmpty()){
        p.keys=Preferences().keys;
        warning="快捷键配置无效，已采用默认组合。";
    }
}

QString Settings::write(const Preferences &p)
{
    if(!blocked.isEmpty())return blocked;
    auto doc=original;
    doc["version"]=1;
    doc["quick"]=p.quick;
    doc["trayClick"]=names[p.trayClick];
    auto capture=doc.value("capture").toObject();
    capture["showDimensions"]=p.showDimensions;
    capture["includeCursor"]=p.includeCursor;
    capture["hidePins"]=p.hidePins;
    capture["detectWindows"]=p.detectWindows;
    capture["snapEdges"]=p.snapEdges;
    capture["guides"]=p.guides;
    capture["magnifier"]=p.magnifier;
    capture["doubleCopy"]=p.doubleCopy;
    capture["shadeTransparency"]=p.shadeTransparency;
    doc["capture"]=capture;
    auto pin=doc.value("pin").toObject();
    pin["allowThrough"]=p.allowThrough;
    pin["rightRestore"]=p.rightRestore;
    pin["opacity"]=p.pinOpacity;
    pin["zoomStep"]=p.zoomStep;
    pin["doubleClickCopies"]=p.doubleClickCopies;
    pin["doubleClickEdits"]=p.doubleClickEdits;
    doc["pin"]=pin;
    auto keys=doc.value("hotkeys").toObject();
    for(int i=0;i<ActionCount;i++)keys[names[i]]=p.keys[i].toString(QKeySequence::PortableText);
    doc["hotkeys"]=keys;
    auto style=doc.value("annotation").toObject();
    style["rememberTool"]=p.rememberTool;
    style["lastTool"]=p.lastTool;
    style["defaultColor"]=p.defaultColor.name();
    style["mosaic"]=p.mosaic;
    style["rememberColor"]=p.rememberColor;
    style["screenWidth"]=p.screenWidth;
    style["rememberWidth"]=p.rememberWidth;
    style["rememberSize"]=p.rememberSize;
    style["color"]=p.color.name();
    style["width"]=p.width;
    style["fontSize"]=p.fontSize;
    doc["annotation"]=style;
    auto storage=doc.value("storage").toObject();
    storage["autoSave"]=p.autoSave;
    storage["copyAfterSave"]=p.copyAfterSave;
    storage["remember"]=p.rememberFolder;
    storage["folder"]=p.folder;
    storage["last"]=p.lastFolder;
    doc["storage"]=storage;
    if(!QDir().mkpath(QFileInfo(file).absolutePath()))return "无法创建配置目录";
    QSaveFile f(file);
    const auto data=QJsonDocument(doc).toJson();
    if(!f.open(QIODevice::WriteOnly)||f.write(data)!=data.size()||!f.commit())
        return "设置保存失败："+f.errorString();
    original=doc;
    return {};
}

QString Settings::retry()
{
    auto error=hotkeys.bindAvailable(current.keys);
    emit changed();
    return error;
}

QString Settings::setStartup(bool enabled)
{
    auto error=login.set(enabled);
    emit changed();
    return error;
}

QString Settings::apply(Preferences next,bool reset)
{
    if(reset)next=Preferences();
    if(!blocked.isEmpty())return blocked;
    if(next.trayClick<DefaultCapture || next.trayClick>QuickCapture ||
       !next.defaultColor.isValid() || next.defaultColor.alpha()!=255 ||
       next.shadeTransparency<0 || next.shadeTransparency>100 ||
       next.pinOpacity<10 || next.pinOpacity>100 ||
       !QList<int>{5,10,15,20,25,50}.contains(next.zoomStep) ||
       !QList<int>{8,16,32}.contains(next.mosaic))return "设置值超出可用范围";
    if(!next.rememberTool || !tools.contains(next.lastTool))next.lastTool.clear();
    if(!next.rememberColor || next.defaultColor!=current.defaultColor)next.color=next.defaultColor;
    if(!next.rememberWidth)next.width=4;
    if(!next.rememberSize)next.fontSize=28;
    if(!next.rememberFolder || next.folder!=current.folder)next.lastFolder.clear();
    if(!next.folder.isEmpty() && next.folder!=current.folder && !writableDirectory(next.folder))
        return "目录不存在或不可写，请重新选择。";
    if(next.autoSave && !current.autoSave && !writableDirectory(next.folder.isEmpty()?
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation):next.folder))
        return "请先选择一个可写的默认保存目录。";
    auto persist=[&]() -> QString {
        QString previous;
        bool disabled=false;
        if(reset){
            auto state=login.state(&previous);
            if(state==LoginStart::Unavailable || state==LoginStart::Foreign)
                return "启动项不可访问或同名项不属于本程序，未重置。";
            if(state!=LoginStart::Off){
                if(auto error=login.set(false);!error.isEmpty())return error;
                disabled=true;
            }
        }
        auto error=write(next);
        if(!error.isEmpty() && disabled && !login.restore(previous).isEmpty())
            error+="。自启恢复失败，请核对系统设置。";
        return error;
    };
    QString error;
    if(next.keys!=current.keys || reset){
        if(auto invalid=GlobalHotkey::validate(next.keys);!invalid.isEmpty())return invalid;
        auto desired=next.keys;
        const auto active=hotkeys.active();
        // A conflict at launch must not block changes to other shortcuts.
        if(!reset)for(int i=0;i<ActionCount;i++)
            if(next.keys[i]==current.keys[i] && active[i].isEmpty())desired[i]=QKeySequence();
        error=hotkeys.replace(desired,persist);
    }else error=persist();
    if(error.isEmpty())current=next;
    emit changed();
    return error;
}

bool Settings::writableDirectory(const QString &path)
{
    if(path.isEmpty() || !QDir::isAbsolutePath(path) || !QFileInfo(path).isDir())return false;
    QTemporaryFile probe(QDir(path).filePath(".C_Screen-XXXXXX"));
    return probe.open();
}

QString Settings::initialDirectory() const
{
    const QStringList choices={current.rememberFolder?current.lastFolder:QString(),current.folder,
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)};
    for(const auto &dir:choices)if(writableDirectory(dir))return dir;
    return QDir::homePath();
}

QString Settings::defaultDirectory() const
{
    return current.folder.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::PicturesLocation):current.folder;
}

void Settings::rememberTool(QString name)
{
    if(!current.rememberTool || name==current.lastTool || !tools.contains(name))return;
    auto p=current;
    p.lastTool=name;
    if(auto error=apply(p);!error.isEmpty())emit failure(error);
}

void Settings::savedIn(QString dir)
{
    if(!current.rememberFolder || dir==current.lastFolder)return;
    auto p=current;
    p.lastFolder=dir;
    auto error=apply(p);
    if(!error.isEmpty())emit failure(error);
}

void Settings::remember(QColor ink,int width,int size)
{
    auto p=current;
    if(p.rememberColor)p.color=ink;
    if(p.rememberWidth)p.width=width;
    if(p.rememberSize)p.fontSize=size;
    if(p.color==current.color && p.width==current.width && p.fontSize==current.fontSize)return;
    auto error=apply(p);
    if(!error.isEmpty())emit failure(error);
}
