; Compile via scripts/build-installer.ps1 using the portable ZIP as the payload.
[Setup]
AppId=Clouds-Na.C_Screen
AppName=Cloudscreen
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
AppPublisher=Clouds-Na
AppPublisherURL=https://github.com/Clouds-Na/Cloudscreen
AppSupportURL=https://github.com/Clouds-Na/Cloudscreen/issues
AppUpdatesURL=https://github.com/Clouds-Na/Cloudscreen/releases
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DefaultDirName={localappdata}\Programs\Cloudscreen
DefaultGroupName=Cloudscreen
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=no
AllowNoIcons=yes
WizardStyle=modern dynamic
SetupIconFile=..\resources\C_Screen.ico
UninstallDisplayIcon={app}\Cloudscreen.ico
OutputBaseFilename=Cloudscreen-Setup-x64
Compression=lzma2
SolidCompression=yes
CloseApplications=no
RestartApplications=no
UsePreviousTasks=no
LicenseFile=..\LICENSE

[Languages]
Name: "zhcn"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Messages]
WelcomeLabel2=此向导将为当前用户安装 [name/ver]。%n%n请先从系统托盘退出正在运行的 Cloudscreen。升级时沿用原目录即可保留设置。%n%n安装完成后，按 Ctrl+Alt+A 开始截图，右键托盘图标可更改快捷键。
FinishedLabel=已安装 [name]。%n%n程序启动后常驻系统托盘。默认按 Ctrl+Alt+A 截图，按 Ctrl+Alt+K 从剪贴板贴图。

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "快捷方式"
Name: "autostart"; Description: "登录 Windows 时自动启动 Cloudscreen"; GroupDescription: "启动选项"; Flags: unchecked

[InstallDelete]
Type: files; Name: "{group}\C_Screen.lnk"; Check: IsLegacyUpgrade
Type: files; Name: "{group}\卸载 C_Screen.lnk"; Check: IsLegacyUpgrade
Type: files; Name: "{userdesktop}\C_Screen.lnk"; Check: IsLegacyUpgrade
Type: files; Name: "{app}\C_Screen.ico"; Check: IsLegacyUpgrade
Type: files; Name: "{app}\C_Screen.exe"; Check: IsLegacyUpgrade

[Files]
Source: "{#Payload}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\resources\C_Screen.ico"; DestDir: "{app}"; DestName: "Cloudscreen.ico"; Flags: ignoreversion

[Icons]
Name: "{group}\Cloudscreen"; Filename: "{app}\Cloudscreen.exe"; IconFilename: "{app}\Cloudscreen.ico"; WorkingDir: "{app}"
Name: "{group}\卸载 Cloudscreen"; Filename: "{uninstallexe}"
Name: "{userdesktop}\Cloudscreen"; Filename: "{app}\Cloudscreen.exe"; IconFilename: "{app}\Cloudscreen.ico"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Cloudscreen.exe"; Description: "启动 Cloudscreen"; Flags: nowait postinstall skipifsilent

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  RunName = 'C_Screen';
var
  InitializedTasks: Boolean;

function IsLegacyUpgrade: Boolean;
var OldPath: String;
begin
  Result := RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Clouds-Na.C_Screen_is1', 'InstallLocation', OldPath)
    and (CompareText(RemoveBackslashUnlessRoot(OldPath), ExpandConstant('{app}')) = 0)
    and FileExists(ExpandConstant('{app}\C_Screen.exe'));
end;

function StartupCommand: String;
begin
  Result := '"' + ExpandConstant('{app}\Cloudscreen.exe') + '" --autostart';
end;

function LegacyCommand: String;
begin
  Result := '"' + ExpandConstant('{app}\C_Screen.exe') + '" --autostart';
end;

function OwnsStartup: Boolean;
var Value: String;
begin
  Result := RegQueryStringValue(HKCU, RunKey, RunName, Value) and
            ((CompareText(Value, StartupCommand) = 0) or (CompareText(Value, LegacyCommand) = 0));
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpSelectTasks) and not InitializedTasks then begin
    InitializedTasks := True;
    if OwnsStartup then WizardSelectTasks('autostart');
    if (FileExists(ExpandConstant('{app}\Cloudscreen.exe')) or FileExists(ExpandConstant('{app}\C_Screen.exe'))) and
       not FileExists(ExpandConstant('{userdesktop}\C_Screen.lnk')) and
       not FileExists(ExpandConstant('{userdesktop}\Cloudscreen.lnk')) then
      WizardSelectTasks('!desktopicon');
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if WizardIsTaskSelected('autostart') then begin
    if RegValueExists(HKCU, RunKey, RunName) and not OwnsStartup then
      Result := '同名启动项指向其他位置。请先在原程序关闭自启，或返回取消勾选自启。'
    else if Length(StartupCommand) > 260 then
      Result := '自动启动路径过长。请选择较短的安装路径，或取消勾选自启。';
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then Exit;
  if WizardIsTaskSelected('autostart') or (WizardSilent and OwnsStartup) then begin
    if (not RegValueExists(HKCU, RunKey, RunName)) or OwnsStartup then
      if not RegWriteStringValue(HKCU, RunKey, RunName, StartupCommand) then
        SuppressibleMsgBox('启动项设置失败，请在程序设置中重试。', mbError, MB_OK, IDOK);
  end else if not WizardSilent and OwnsStartup then
    RegDeleteValue(HKCU, RunKey, RunName);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then begin
    if OwnsStartup then RegDeleteValue(HKCU, RunKey, RunName);
    if not UninstallSilent and FileExists(ExpandConstant('{userappdata}\C_Screen\settings.json')) then
      if MsgBox('是否同时删除当前用户的共享设置？其他版本也可能使用这些设置。已保存的图片不会被删除。', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DeleteFile(ExpandConstant('{userappdata}\C_Screen\settings.json'));
  end;
end;
