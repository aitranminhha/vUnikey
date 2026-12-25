; ============================================================
; vUnikey Installer Script (Inno Setup 6)
; Cai dat vUnikey.exe (x64) + vUnikeyTSF64.dll + vUnikeyTSF32.dll
; Cap quyen RX cho ALL APPLICATION PACKAGES (UWP / Edge / Win11 Notepad)
; ============================================================

#define MyAppName      "vUnikey"
#define MyAppVersion   "1.0.0"
#define MyAppPublisher "www.vUnikey.naha.com.vn"
#define MyAppURL       "https://www.vunikey.naha.com.vn"
#define MyAppExeName   "vUnikey-x64.exe"

[Setup]
AppId={{05846C72-A00B-4C40-A2D1-C02D9880F09C}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
OutputBaseFilename=vUnikey-Setup-v{#MyAppVersion}
SetupIconFile=..\src\vUnikeyUI\assets\vUnikey.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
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
Name: "desktopicon"; Description: "Tao bieu tuong tren man hinh Desktop"; GroupDescription: "Tuy chon:"; Flags: unchecked
Name: "autostart";   Description: "Khoi dong vUnikey cung Windows (khay he thong)"; GroupDescription: "Tuy chon:"
Name: "registertsf"; Description: "Cai dat bo go hien dai TSF (khong loi nhay chu tren Chrome/Edge/Word)"; GroupDescription: "Tuy chon:"

[Files]
Source: "..\dist_release\vUnikey-x64.exe";    DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist_release\vUnikeyTSF64.dll";   DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist_release\vUnikeyTSF32.dll";   DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md";                       DestDir: "{app}"; Flags: ignoreversion
Source: "register_tsf.ps1";                   DestDir: "{app}"; Flags: ignoreversion
Source: "unregister_tsf.ps1";                 DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}";         Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Go cai dat {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}";   Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "vUnikey"; ValueData: """{app}\{#MyAppExeName}"""; Flags: uninsdeletevalue; Tasks: autostart

[Run]
; Cap quyen RX cho ALL APPLICATION PACKAGES (*S-1-15-2-1) de UWP/Sandbox load duoc TSF DLL
Filename: "{sys}\icacls.exe"; Parameters: """{app}"" /grant ""*S-1-15-2-1:(OI)(CI)RX"" /T /C"; Flags: runhidden; Tasks: registertsf
; Dang ky TSF 64-bit & 32-bit (WOW64)
Filename: "{sys}\regsvr32.exe";    Parameters: "/s ""{app}\vUnikeyTSF64.dll"""; Flags: runhidden; Tasks: registertsf
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/s ""{app}\vUnikeyTSF32.dll"""; Flags: runhidden; Tasks: registertsf; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))
; Khoi chay vUnikey sau khi cai xong
Filename: "{app}\{#MyAppExeName}"; Description: "Khoi chay {#MyAppName} ngay"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{sys}\regsvr32.exe";    Parameters: "/u /s ""{app}\vUnikeyTSF64.dll"""; Flags: runhidden; RunOnceId: "UnregTSF64"
Filename: "{syswow64}\regsvr32.exe"; Parameters: "/u /s ""{app}\vUnikeyTSF32.dll"""; Flags: runhidden; RunOnceId: "UnregTSF32"; Check: FileExists(ExpandConstant('{syswow64}\regsvr32.exe'))
