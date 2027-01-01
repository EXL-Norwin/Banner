#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif
#ifndef BinDir
  #define BinDir "..\..\build\Release"
#endif
#define Service "EXLNorwinBannerImages"
#define InstallRoot "{commonpf64}\EXL-Norwin Banner"

[Setup]
AppId={{7D2E3A16-062A-444D-83DC-BD32DE302CB7}
AppName=Banner
AppVersion={#MyAppVersion}
VersionInfoVersion={#MyAppVersion}
AppPublisher=BSJOps
VersionInfoCompany=BSJOps
DefaultDirName={#InstallRoot}
UsePreviousAppDir=no
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#if Ver >= EncodeVer(7, 0, 0)
SetupArchitecture=x64
#endif
UninstallDisplayIcon={app}\Banner.exe
OutputDir=..\release\installer
OutputBaseFilename=Banner-Setup
Compression=lzma2/fast
SolidCompression=yes
WizardStyle=modern
AppMutex=Local\EXLNorwinBanner

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "images"; Description: "Generate a PNG with the hostname and IP address before sign-in"; GroupDescription: "Optional lock-screen service (requires separate Windows policy)"; Flags: unchecked

[Files]
Source: "{#BinDir}\Banner.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BinDir}\BannerImages.exe"; DestDir: "{app}"; Tasks: images; Flags: ignoreversion

[Dirs]
Name: "{app}\Images"; Tasks: images

[Icons]
Name: "{autoprograms}\Banner"; Filename: "{app}\Banner.exe"; WorkingDir: "{app}"
Name: "{autoprograms}\Banner Settings"; Filename: "{app}\Banner.exe"; Parameters: "--settings"; WorkingDir: "{app}"
Name: "{autodesktop}\Banner"; Filename: "{app}\Banner.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Registry]
Root: HKLM64; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "EXL-Norwin Banner"; ValueData: """{app}\Banner.exe"""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\Banner.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,Banner}"; Flags: nowait postinstall skipifsilent runasoriginaluser

[UninstallRun]
Filename: "{sys}\sc.exe"; Parameters: "stop {#Service}"; Tasks: images; Flags: runhidden waituntilterminated; RunOnceId: "StopBannerImages"
Filename: "{sys}\sc.exe"; Parameters: "delete {#Service}"; Tasks: images; Flags: runhidden waituntilterminated; RunOnceId: "DeleteBannerImages"

[UninstallDelete]
Type: files; Name: "{app}\color.txt"
Type: files; Name: "{app}\Images\Banner.png"; Tasks: images
Type: files; Name: "{app}\Images\Banner.tmp"; Tasks: images
Type: dirifempty; Name: "{app}\Images"; Tasks: images

[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  if CompareText(ExpandConstant('{app}'), ExpandConstant('{#InstallRoot}')) <> 0 then
    Result := 'Banner must be installed in its protected Program Files folder.'
  else if FileExists(ExpandConstant('{app}\Banner.exe')) or
          RegValueExists(HKLM64, 'Software\Microsoft\Windows\CurrentVersion\Run', 'EXL-Norwin Banner') or
          RegKeyExists(HKLM64, 'SYSTEM\CurrentControlSet\Services\{#Service}') then
    Result := 'Remove the existing Banner installation before continuing. Record your current color first.';
end;

function RunSystemTool(const Tool, Args: String): Boolean;
var
  Code: Integer;
begin
  Result := Exec(ExpandConstant('{sys}\') + Tool, Args, '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
  Log(Format('%s returned %d', [Tool, Code]));
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep <> ssPostInstall) or not WizardIsTaskSelected('images') then exit;
  if not RunSystemTool('icacls.exe', ExpandConstant('"{app}\Images" /grant *S-1-5-19:(OI)(CI)M')) then
    RaiseException('Cannot grant Local Service access to the image directory.');
  if not RunSystemTool('sc.exe', ExpandConstant('create {#Service} binPath= "\"{app}\BannerImages.exe\"" start= auto obj= "NT AUTHORITY\LocalService" DisplayName= "Banner Image Generator"')) then
    RaiseException('Could not register the Banner image service.');
  if not RunSystemTool('sc.exe', 'start {#Service}') then begin
    RunSystemTool('sc.exe', 'delete {#Service}');
    RaiseException('Could not start the Banner image service.');
  end;
end;
