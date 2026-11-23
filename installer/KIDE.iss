#define MyAppName "KIDE"
#ifndef MyAppVersion
#define MyAppVersion "0.1.2"
#endif
#ifndef MySourceDir
#define MySourceDir "D:\KIDE\release\KIDE-0.1.2"
#endif
#define MyAppPublisher "KIDE"
#define MyAppExeName "KIDE.exe"

[Setup]
AppId={{8F2F5D5A-2B8A-4C1E-9B2B-7E6C1A3D4F50}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppComments=KIDE - C++ contest IDE
VersionInfoVersion={#MyAppVersion}.0
VersionInfoDescription={#MyAppName} Setup
VersionInfoProductName={#MyAppName}
VersionInfoProductVersion={#MyAppVersion}
DefaultDirName={localappdata}\Programs\KIDE
DefaultGroupName=KIDE
DisableProgramGroupPage=yes
AllowNoIcons=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=D:\KIDE\release
OutputBaseFilename=KIDE-Setup-x64-{#MyAppVersion}
SetupIconFile=D:\KIDE\windows\KIDE.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
UsePreviousAppDir=yes
SetupLogging=yes
SourceDir={#MySourceDir}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Additional icons:"

[Files]
Source: "app\*"; DestDir: "{app}"; Excludes: "webview2-data\*,saved\*,kide-oj.ini,*.log"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\KIDE"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"
Name: "{autodesktop}\KIDE"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch KIDE"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}\logs"
