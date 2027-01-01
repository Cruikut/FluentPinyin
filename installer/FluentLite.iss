#define AppTitle "流光拼音 · 轻量版"
#define AppVersion "1.3.0"
#define SourceRoot "..\artifacts\app"
[Setup]
AppId={{61A8EEDF-7AEC-4CB3-B716-B64DA087F330}
AppName={#AppTitle}
AppVersion={#AppVersion}
AppVerName={#AppTitle} {#AppVersion}
AppPublisher=流光拼音
DefaultDirName={autopf}\FluentPinyinLite
DefaultGroupName=流光拼音轻量版
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
SetupMutex=FluentPinyinLiteSetupMutex
DisableDirPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
MinVersion=10.0.22000
OutputDir=..\release
OutputBaseFilename=FluentPinyinLite-{#AppVersion}-Setup-x64
Compression=lzma2/max
SolidCompression=yes
SetupIconFile=..\.cache\lite.ico
WizardStyle=modern
DisableWelcomePage=no
CloseApplications=no
RestartApplications=no
UninstallDisplayIcon={app}\FluentLite.exe
UninstallDisplayName={#AppTitle}
VersionInfoDescription=流光拼音轻量版安装程序
VersionInfoVersion=1.30.0.0
VersionInfoProductTextVersion={#AppVersion}
VersionInfoProductName={#AppTitle}
InfoBeforeFile=before.txt
[Languages]
Name: "zh"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
[Tasks]
Name: "enable"; Description: "为当前登录账户启用流光拼音（保留其他输入法和默认顺序）"; Flags: checkedonce
Name: "startup"; Description: "登录 Windows 时自动启动流光拼音后台（此计算机所有用户）"; Flags: unchecked
[Files]
Source: "{#SourceRoot}\Uninstall.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\FluentText.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\FluentExtras.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\FluentExtras.exe.config"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\FluentLite.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\rime.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\data\build\*"; DestDir: "{app}\data\build"; Flags: ignoreversion
Source: "{#SourceRoot}\*-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\使用说明.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceRoot}\FluentLiteTsf64.dll"; DestDir: "{app}"; DestName: "FluentLiteTsf64-1300.dll"; Flags: 64bit regserver ignoreversion uninsrestartdelete
Source: "{#SourceRoot}\FluentLiteTsf32.dll"; DestDir: "{app}"; DestName: "FluentLiteTsf32-1300.dll"; Flags: 32bit regserver ignoreversion uninsrestartdelete
[Icons]
Name: "{group}\卸载流光拼音"; Filename: "{uninstallexe}"
Name: "{group}\快捷短语"; Filename: "{app}\FluentExtras.exe"; Parameters: "--settings 3"
Name: "{group}\输入与个人词库"; Filename: "{app}\FluentExtras.exe"; Parameters: "--settings 0"
Name: "{group}\AI 服务"; Filename: "{app}\FluentExtras.exe"; Parameters: "--settings 1"
Name: "{group}\流光拼音"; Filename: "{app}\FluentLite.exe"; Parameters: "--background"
Name: "{group}\输入法设置"; Filename: "{app}\FluentLite.exe"
Name: "{group}\检测输入法"; Filename: "{app}\FluentLite.exe"; Parameters: "--diagnose"
Name: "{group}\为当前账户启用流光拼音"; Filename: "{app}\FluentLite.exe"; Parameters: "--enable"
Name: "{group}\使用说明"; Filename: "{app}\使用说明.txt"
Name: "{commonstartup}\流光拼音轻量版"; Filename: "{app}\FluentLite.exe"; Parameters: "--background"; Tasks: startup
[Run]
; Start before enabling the language profile, independent of the Finish page.
Filename: "{app}\FluentLite.exe"; Parameters: "--background"; Flags: runasoriginaluser nowait skipifsilent; StatusMsg: "正在启动流光拼音后台…"
Filename: "{app}\FluentLite.exe"; Parameters: "--verify-startup"; Flags: runasoriginaluser waituntilterminated skipifsilent; StatusMsg: "正在检查输入后台…"
Filename: "{app}\FluentLite.exe"; Parameters: "--enable"; Tasks: enable; Flags: runasoriginaluser waituntilterminated; StatusMsg: "正在为当前账户启用流光拼音…"
Filename: "{app}\使用说明.txt"; Description: "查看输入与卸载说明"; Flags: postinstall shellexec unchecked skipifsilent
[UninstallRun]
Filename: "{app}\FluentLite.exe"; Parameters: "--quit"; Flags: waituntilterminated skipifdoesntexist; RunOnceId: "StopLite"
Filename: "{app}\FluentLite.exe"; Parameters: "--disable"; Flags: waituntilterminated skipifdoesntexist; RunOnceId: "DisableLite"
[Code]
{ Probe without truncating or changing the installed executable. Older
  versions had no mutex for settings, and can have several open windows. }
function ExtrasBusy: Boolean;
var
  Path: String;
  Probe: TFileStream;
begin
  Result := False;
  Path := ExpandConstant('{app}\FluentExtras.exe');
  if not FileExists(Path) then exit;
  try
    Probe := TFileStream.Create(Path, fmOpenReadWrite or fmShareDenyNone);
    Probe.Free;
  except
    Result := True;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  OldHost: String;
  ExitCode: Integer;
  N: Integer;
begin
  Result := '';
  if ExtrasBusy then begin
    Result := '暂时不能更新流光的扩展程序。请保存修改，关闭所有流光设置、AI 服务及纠错窗口，等待几秒后重试。若窗口已关闭，请检查安装目录的写入权限。';
    exit;
  end;
  if not CheckForMutexes('Local\FluentPinyinLiteHostV1') then exit;
  OldHost := ExpandConstant('{app}\FluentLite.exe');
  if FileExists(OldHost) then
    ExecAsOriginalUser(OldHost, '--quit', ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, ExitCode);
  for N := 1 to 40 do begin
    if not CheckForMutexes('Local\FluentPinyinLiteHostV1') then exit;
    Sleep(100);
  end;
  Result := '流光拼音轻量版仍在运行，请右击托盘图标或桌面状态栏退出它，再重试。无需卸载旧版。';
end;
