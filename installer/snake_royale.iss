; made by Tangsang rai
; SNAKE ROYALE — Inno Setup installer script.
;
; Build:  "C:\Users\<you>\AppData\Local\Programs\Inno Setup 6\ISCC.exe" installer\snake_royale.iss
;   or:   ./build.sh installer      (does the dist sync, then calls ISCC)
;
; Output: dist\SnakeRoyale-Setup-<version>.exe
; Payload: the game exe, the dedicated server exe, libraylib.dll, server.txt.example
;          and a short quick-start README - a flat folder, nothing else.
;          (Sounds, typefaces and their OFL licence texts are all baked into
;          snake_royale.exe, so no assets/ directory ships.)

#define AppName "Snake Royale"
#define AppVersion "1.0.3"
#define AppPublisher "Tangsang rai"
#define AppExeName "snake_royale.exe"
#define AppId "{{AF6A27A5-CAA3-4065-8DA6-3F3EF2BFD43B}"

[Setup]
AppId={#AppId}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
VersionInfoVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
VersionInfoDescription={#AppName} Setup
AppCopyright={#AppPublisher}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
AllowNoIcons=yes
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#AppExeName}
OutputDir=..\dist
OutputBaseFilename=SnakeRoyale-Setup-{#AppVersion}
SetupIconFile=..\assets\icon.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; admin: {autopf} becomes C:\Program Files, which is where a game belongs. With
; "lowest" Inno maps {autopf} to %LOCALAPPDATA%\Programs and the install silently lands
; in AppData. The user can still pick "install just for me" (-> AppData, no UAC prompt)
; because overrides are allowed.
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts:"
Name: "startmenu"; Description: "Create a &Start Menu shortcut"; GroupDescription: "Shortcuts:"

[Files]
Source: "..\dist\{#AppExeName}";             DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\snake_royale_server.exe";   DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\libraylib.dll";             DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\README.txt";                DestDir: "{app}"; Flags: ignoreversion isreadme
Source: "..\dist\server.txt.example";        DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Tasks: startmenu
Name: "{group}\Dedicated Server"; Filename: "{app}\snake_royale_server.exe"; Tasks: startmenu
Name: "{group}\Quick start (README)"; Filename: "{app}\README.txt"; Tasks: startmenu
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"; Tasks: startmenu
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "Play {#AppName}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\coil_profile.cfg"
Type: files; Name: "{app}\server.txt"
Type: dirifempty; Name: "{app}"
