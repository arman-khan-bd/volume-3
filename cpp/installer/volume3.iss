#ifndef MyAppVersion
  #define MyAppVersion "0.3.0"
#endif

[Setup]
AppId={{8D6B4F9E-3C2A-4D7B-9A41-2E8C7D60F301}
AppName=Volume 3
AppVersion={#MyAppVersion}
AppPublisher=Volume 3 Contributors
DefaultDirName={localappdata}\Volume 3
DefaultGroupName=Volume 3
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=.
OutputBaseFilename=Volume.3_{#MyAppVersion}_x64-setup
SetupIconFile=..\..\src-tauri\icons\icon.ico
UninstallDisplayIcon={app}\volume-3.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes

[Files]
Source: "..\build\volume-3.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Volume 3"; Filename: "{app}\volume-3.exe"
Name: "{autoprograms}\Uninstall Volume 3"; Filename: "{uninstallexe}"

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "Volume 3"; ValueData: """{app}\volume-3.exe"" --minimized"; Flags: uninsdeletevalue

[Run]
Filename: "{app}\volume-3.exe"; Description: "Launch Volume 3"; Flags: nowait postinstall skipifsilent

[Code]
function InitializeSetup(): Boolean;
var
  Rc: Integer;
begin
  Exec('taskkill.exe', '/F /IM volume-3.exe', '', SW_HIDE, ewWaitUntilTerminated, Rc);
  Result := True;
end;

function InitializeUninstall(): Boolean;
var
  Rc: Integer;
begin
  Exec('taskkill.exe', '/F /IM volume-3.exe', '', SW_HIDE, ewWaitUntilTerminated, Rc);
  Result := True;
end;
