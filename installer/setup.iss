; Built by the package_installer target, which passes Version.
#define Name "Tablet Farming Helper"

[Setup]
; Never change AppId: it is how an update finds the installed version.
AppId={{6E0B7C52-3E0B-4C0E-9B57-2D1C5A8F4E61}
AppName={#Name}
AppVersion={#Version}
AppVerName={#Name} {#Version}
AppPublisher={#Name}
VersionInfoVersion={#Version}
; For this user only, so Windows does not ask for an administrator.
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#Name}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
; Held by the app while it runs (app/main.cpp), so unsaved filter changes are never lost.
AppMutex=TabletFarmingHelper
CloseApplications=no
DisableWelcomePage=no
DisableProgramGroupPage=yes
DisableReadyPage=yes
OutputDir=..\dist
OutputBaseFilename={#Name} Setup
SetupIconFile=..\app\icon\app.ico
UninstallDisplayIcon={app}\{#Name}.exe
WizardStyle=modern dark hidebevels includetitlebar
WizardBackColor=#121213
WizardImageBackColor=#121213
WizardSmallImageBackColor=#121213
WizardImageFile=..\app\icon\side-*.bmp
WizardSmallImageFile=..\app\icon\corner-*.png
Compression=lzma2/max
SolidCompression=yes

[Messages]
WelcomeLabel1=Tablet Farming Helper
WelcomeLabel2=Plan your tablets, Waystones, atlas, gear and crafting for Path of Exile 2, and give your loot filter its own look.%n%nYour own loot filters are never changed. The app saves its changes as a new filter.
FinishedHeadingLabel=Ready to farm
FinishedLabelNoIcons=Tablet Farming Helper is installed.
FinishedLabel=Tablet Farming Helper is installed. You can open it from the Start menu.
ClickFinish=
SelectTasksLabel2=Choose any extras, then click Install.

[Tasks]
Name: desktopicon; Description: "Put an icon on the desktop"

[Files]
Source: "..\dist\{#Name}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Name}.exe"
Name: "{autodesktop}\{#Name}"; Filename: "{app}\{#Name}.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\{#Name}.exe"; Description: "Open Tablet Farming Helper"; Flags: postinstall nowait skipifsilent

[UninstallDelete]
; Only temporary files. Choices in the registry stay for the next install.
Type: filesandordirs; Name: "{localappdata}\TabletFarmingHelper\{#Name}\cache"

[Code]
// There is no summary page, so the choices page is the one that starts the installation.
procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectTasks then
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
end;
