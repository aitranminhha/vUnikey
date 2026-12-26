; ============================================================
; vUnikey Installer Script (Inno Setup 6)
; Cai dat vUnikey-x64.exe + vUnikeyTSF64.dll + vUnikeyTSF32.dll
; Cap quyen RX cho ALL APPLICATION PACKAGES (UWP / Edge / Win11 Notepad)
; Ho tro Restart Manager khi DLL TSF dang duoc trinh duyet/Word giu khoa
; ============================================================

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif

#define MyAppName      "vUnikey"
#define MyAppPublisher "www.vUnikey.naha.com.vn"
#define MyAppURL       "https://www.vunikey.naha.com.vn"
#define MyAppExeName   "vUnikey-x64.exe"

[Setup]
AppId={{05846C72-A00B-4C40-A2D1-C02D9880F09C}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL=https://github.com/aitranminhha/vUnikey/releases
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
OutputBaseFilename=vUnikey-Setup-v{#MyAppVersion}
SetupIconFile=..\src\vUnikeyUI\assets\vUnikey.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName} — Bo go tieng Viet ({#MyAppVersion})
LicenseFile=..\LICENSE
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=yes
MinVersion=10.0.17763

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Tao bieu tuong tren man hinh Desktop (Create Desktop shortcut)"; GroupDescription: "Tuy chon / Options:"; Flags: unchecked
Name: "autostart";   Description: "Khoi dong vUnikey cung Windows (Start with Windows)"; GroupDescription: "Tuy chon / Options:"
Name: "registertsf"; Description: "Cai dat bo go hien dai TSF (khong loi nhay chu tren Chrome/Edge/Word)"; GroupDescription: "Tuy chon / Options:"

[Files]
Source: "..\dist_release\vUnikey-x64.exe";          DestDir: "{app}"; Flags: ignoreversion restartreplace
Source: "..\dist_release\vUnikeyTSF64.dll";         DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\dist_release\vUnikeyTSF32.dll";         DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "..\README.md";                             DestDir: "{app}"; Flags: ignoreversion
Source: "..\PRIVACY.md";                            DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE";                               DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\Huong_Dan_Su_Dung.md";             DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\docs\NAHA_AI_Brains_IPC_Protocol.md";   DestDir: "{app}\docs"; Flags: ignoreversion
Source: "register_tsf.ps1";                         DestDir: "{app}"; Flags: ignoreversion
Source: "unregister_tsf.ps1";                       DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}";               Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Huong dan su dung vUnikey";  Filename: "{app}\docs\Huong_Dan_Su_Dung.md"
Name: "{group}\Go cai dat {#MyAppName}";    Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}";         Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "vUnikey"; ValueData: """{app}\{#MyAppExeName}"""; Flags: uninsdeletevalue; Tasks: autostart

[Run]
; Cap quyen RX cho ALL APPLICATION PACKAGES (*S-1-15-2-1) de UWP/Sandbox (Edge, Win11 Notepad) load duoc TSF DLL
Filename: "{sys}\icacls.exe"; Parameters: """{app}"" /grant ""*S-1-15-2-1:(OI)(CI)RX"" /T /C"; Flags: runhidden; Tasks: registertsf
; Dang ky TSF 64-bit & 32-bit (WOW64)
Filename: "{sys}\regsvr32.exe";    Parameters: "/s ""{app}\vUnikeyTSF64.dll"""; Flags: runhidden; Tasks: registertsf
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/s ""{app}\vUnikeyTSF32.dll"""; Flags: runhidden; Tasks: registertsf; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))
; Khoi chay vUnikey sau khi cai xong
Filename: "{app}\{#MyAppExeName}"; Description: "Khoi chay {#MyAppName} ngay (Launch vUnikey now)"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; Dong tien trinh vUnikey dang chay truoc khi go cai dat
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM vUnikey-x64.exe"; Flags: runhidden; RunOnceId: "KillvUnikey64"
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM vUnikey.exe";     Flags: runhidden; RunOnceId: "KillvUnikey"
; Huy dang ky TSF 64-bit & 32-bit sach se
Filename: "{sys}\regsvr32.exe";    Parameters: "/u /s ""{app}\vUnikeyTSF64.dll"""; Flags: runhidden; RunOnceId: "UnregTSF64"
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/u /s ""{app}\vUnikeyTSF32.dll"""; Flags: runhidden; RunOnceId: "UnregTSF32"; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))

[Code]
// Tu dong dong vUnikey dang chay truoc khi nang cap/cai de
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM vUnikey-x64.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM vUnikey.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Result := '';
end;
