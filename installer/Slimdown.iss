; Slimdown installer (Inno Setup 6). Built by scripts\package.ps1, which passes
; /DAppVersion=... /DStageDir=... /DOutputDir=... and, when signing, /DSign and /Sslimdownsign=...

#ifndef AppVersion
  #error AppVersion is not defined; build with scripts\package.ps1
#endif

#define AppName "Slimdown"
#define AppPublisher "Fukuoka Shimin Hall Service, Inc."
#define AppURL "https://apps.fhs.co.jp/slimdown/"
#define AppExeName "Slimdown.exe"

[Setup]
AppId={{EE5C3632-2E64-47A2-943D-B8AB6B2C2F0C}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}
AppCopyright=Copyright (C) 2026 TOSHIYA INOUE
VersionInfoVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
VersionInfoDescription={#AppName} Setup
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppExeName}
UninstallDisplayName={#AppName}
#ifdef Arm64
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
OutputBaseFilename=Slimdown-{#AppVersion}-arm64-Setup
#else
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=Slimdown-{#AppVersion}-Setup
#endif
PrivilegesRequired=admin
LicenseFile={#StageDir}\licenses\Slimdown-LICENSE-GPL-3.0.txt
OutputDir={#OutputDir}
SetupIconFile=..\res\app_icon.ico
SolidCompression=yes
Compression=lzma2/ultra64
WizardStyle=modern
CloseApplications=yes
#ifdef Sign
SignTool=slimdownsign
SignedUninstaller=yes
#endif

[Languages]
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[InstallDelete]
; Files of older Slimdown builds that are no longer shipped.
Type: files; Name: "{app}\ffprobe.exe"
; Nothing of the other architecture (x64 <-> ARM64) may stay behind.
Type: files; Name: "{app}\*.dll"
Type: filesandordirs; Name: "{app}\platforms"
Type: filesandordirs; Name: "{app}\styles"
Type: filesandordirs; Name: "{app}\imageformats"
Type: filesandordirs; Name: "{app}\iconengines"
Type: filesandordirs; Name: "{app}\licenses"

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExeName}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
// The Python version was installed as "動画圧縮ソフト" (AppId CD26DDAA-...).
// Slimdown replaces it, so remove it silently first if it is there.
const
  OldUninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{CD26DDAA-832B-4E1B-B8AC-E48EED610723}_is1';

function OldUninstaller(var Path: String): Boolean;
begin
  Result := RegQueryStringValue(HKLM, OldUninstallKey, 'UninstallString', Path)
    or RegQueryStringValue(HKCU, OldUninstallKey, 'UninstallString', Path);
  if Result then
    Path := RemoveQuotes(Path);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Path: String;
  Code: Integer;
begin
  if (CurStep = ssInstall) and OldUninstaller(Path) and FileExists(Path) then
  begin
    WizardForm.StatusLabel.Caption := '旧版の「動画圧縮ソフト」を削除しています…';
    Exec(Path, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code);
  end;
end;
