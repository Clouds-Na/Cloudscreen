#include "LoginStart.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <windows.h>

namespace {
constexpr auto run=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto name=L"C_Screen";
}

QString LoginStart::command()
{
    return "\""+QDir::toNativeSeparators(QCoreApplication::applicationFilePath())+"\" --autostart";
}

LoginStart::State LoginStart::state(QString *raw) const
{
    QString value;
    if(!fixture.isEmpty()){
        QSettings file(fixture,QSettings::IniFormat);
        value=file.value("C_Screen").toString();
        if(file.status()!=QSettings::NoError)return Unavailable;
    }else{
        wchar_t text[1024]={};
        DWORD len=sizeof(text);
        auto status=RegGetValueW(HKEY_CURRENT_USER,run,name,RRF_RT_REG_SZ,nullptr,text,&len);
        if(status==ERROR_FILE_NOT_FOUND)value.clear();
        else if(status!=ERROR_SUCCESS)return Unavailable;
        else value=QString::fromWCharArray(text);
    }
    if(raw)*raw=value;
    if(value.isEmpty())return Off;
    if(value.compare(command(),Qt::CaseInsensitive)==0)return Current;
    if(value.count('"')==2 && value.startsWith('"') &&
       (value.endsWith("\\C_Screen.exe\" --autostart",Qt::CaseInsensitive) || value.endsWith("\\Cloudscreen.exe\" --autostart",Qt::CaseInsensitive)))
        return Moved;
    return Foreign;
}

QString LoginStart::restore(const QString &value)
{
    if(!fixture.isEmpty()){
        QSettings file(fixture,QSettings::IniFormat);
        if(value.isEmpty())file.remove("C_Screen");
        else file.setValue("C_Screen",value);
        file.sync();
        if(file.status()!=QSettings::NoError)return "启动设置无法写入";
    }else{
        LSTATUS code;
        if(value.isEmpty()){
            code=RegDeleteKeyValueW(HKEY_CURRENT_USER,run,name);
            if(code==ERROR_FILE_NOT_FOUND)code=ERROR_SUCCESS;
        }else{
            if(value.size()>260)return "程序路径过长，请移到较短路径后重试";
            const auto data=value.toStdWString();
            code=RegSetKeyValueW(HKEY_CURRENT_USER,run,name,REG_SZ,data.c_str(),
                                 DWORD((data.size()+1)*sizeof(wchar_t)));
        }
        if(code!=ERROR_SUCCESS)return QString("启动项更新失败（%1）").arg(code);
    }
    QString actual;
    if(state(&actual)==Unavailable || actual!=value)return "无法核实启动项，请检查 Windows 启动应用";
    return {};
}

QString LoginStart::set(bool enabled)
{
    QString previous;
    const auto before=state(&previous);
    if(before==Foreign || before==Unavailable)return "无法安全修改同名启动项，请检查 Windows 启动应用";
    if((enabled&&before==Current)||(!enabled&&before==Off))return {};
    const auto target=enabled?command():QString();
    auto error=restore(target);
    if(!error.isEmpty()){
        QString current;
        if(state(&current)!=Unavailable && current==target && !restore(previous).isEmpty())
            error+="，旧启动项恢复失败";
    }
    return error;
}
