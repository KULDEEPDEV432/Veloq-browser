[Setup]
AppId={{8E9F4A12-6C5B-4B9D-9E21-7A6F5C4B3D21}
AppName=Veloq Browser
AppVersion=1.0.0
AppVerName=Veloq Browser 1.0.0
AppPublisher=Veloq
DefaultDirName={autopf}\Veloq Browser
DefaultGroupName=Veloq Browser
DisableProgramGroupPage=yes
OutputDir=C:\Veloq_Release_Build\Output
OutputBaseFilename=Veloq_Browser_Setup
SetupIconFile=C:\Veloq_Release_Build\stage\veloq.ico
UninstallDisplayIcon={app}\veloq.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/normal
SolidCompression=yes
WizardStyle=modern
CloseApplications=force
RestartApplications=no
ChangesAssociations=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Additional shortcuts:"

[Files]
Source: "C:\Veloq_Release_Build\stage\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Veloq Browser"; Filename: "{app}\veloq.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Veloq Browser"; Filename: "{app}\veloq.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Registry]
Root: HKLM; Subkey: "SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\veloq.exe"; ValueType: string; ValueName: ""; ValueData: "{app}\veloq.exe"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\veloq.exe"; ValueType: string; ValueName: "Path"; ValueData: "{app}"
Root: HKLM; Subkey: "SOFTWARE\RegisteredApplications"; ValueType: string; ValueName: "Veloq Browser"; ValueData: "Software\Clients\StartMenuInternet\VeloqBrowser\Capabilities"; Flags: uninsdeletevalue
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser"; ValueType: string; ValueName: ""; ValueData: "Veloq Browser"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\veloq.exe,0"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\veloq.exe"""
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "Veloq Browser"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "Veloq Browser - Fast, private glass browser with built-in Shield & AI"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: "{app}\veloq.exe,0"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities\URLAssociations"; ValueType: string; ValueName: "http"; ValueData: "VeloqHTML"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities\URLAssociations"; ValueType: string; ValueName: "https"; ValueData: "VeloqHTML"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities\FileAssociations"; ValueType: string; ValueName: ".htm"; ValueData: "VeloqHTML"
Root: HKLM; Subkey: "SOFTWARE\Clients\StartMenuInternet\VeloqBrowser\Capabilities\FileAssociations"; ValueType: string; ValueName: ".html"; ValueData: "VeloqHTML"
Root: HKLM; Subkey: "SOFTWARE\Classes\VeloqHTML"; ValueType: string; ValueName: ""; ValueData: "Veloq HTML Document"; Flags: uninsdeletekey
Root: HKLM; Subkey: "SOFTWARE\Classes\VeloqHTML\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\veloq.exe,0"
Root: HKLM; Subkey: "SOFTWARE\Classes\VeloqHTML\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\veloq.exe"" -- ""%1"""

[Run]
Filename: "{app}\veloq.exe"; Description: "Launch Veloq Browser"; Flags: nowait postinstall skipifsilent