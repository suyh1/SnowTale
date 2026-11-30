#ifndef AppVersion
  #define AppVersion "1.2.1"
#endif
#ifndef StageDir
  #define StageDir "..\build-win\stage"
#endif

[Setup]
AppId={{CE7E8D28-2D60-4F15-90D2-EE47B26E54C1}
AppName=SnowTale
AppVersion={#AppVersion}
AppPublisher=SnowTale Contributors
AppPublisherURL=https://github.com/suyh1/SnowTale
DefaultDirName={localappdata}\Programs\SnowTale
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.14393
DisableProgramGroupPage=yes
DisableDirPage=yes
UninstallDisplayIcon={app}\SnowTale.exe
SetupIconFile=SnowTale.ico
OutputDir=..\build-win\dist
OutputBaseFilename=SnowTale-{#AppVersion}-win-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
RestartApplications=no
VersionInfoVersion={#AppVersion}.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
#ifexist CompilerPath + "Languages\Unofficial\ChineseSimplified.isl"
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\Unofficial\ChineseSimplified.isl"
#endif

[Files]
Source: "{#StageDir}\SnowTale.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\IAccessible2-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\assets\*"; DestDir: "{app}\assets"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{userprograms}\SnowTale"; Filename: "{app}\SnowTale.exe"

[Registry]
Root: HKCU; Subkey: "Software\SnowTale.Win64"; Flags: uninsdeletekey

[Run]
Filename: "{app}\SnowTale.exe"; Description: "{cm:LaunchProgram,SnowTale}"; Flags: nowait postinstall skipifsilent

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ApprovalKey = 'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run';
  StartupName = 'SnowTale.Win64';
  SettingsKey = 'Software\SnowTale.Win64';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{CE7E8D28-2D60-4F15-90D2-EE47B26E54C1}_is1';

function ConflictingFile(): String;
var
  Files: TArrayOfString;
  I: Integer;
begin
  Files := ['SnowTale.exe', 'LICENSE', 'IAccessible2-LICENSE.txt', 'README.md', 'assets\screensaver_bg.jpg',
    'assets\music\We Wish You.mp3', 'assets\music\Jingle Bells.mp3', 'assets\music\Deck the Halls B.mp3',
    'assets\music\Silent Night.mp3', 'assets\music\Dance Of The Sugar Plum Fairies.mp3',
    'assets\music\winter.mid', 'assets\music\spring.mid', 'assets\music\summer.mid', 'assets\music\autumn.mid'];
  for I := 0 to GetArrayLength(Files) - 1 do begin
    Result := AddBackslash(ExpandConstant('{app}')) + Files[I];
    if FileExists(Result) or DirExists(Result) then Exit;
  end;
  Result := ExpandConstant('{userprograms}\SnowTale.lnk');
  if not FileExists(Result) then Result := '';
end;

function CloseCopy(): Boolean;
var
  ProgramPath: String;
  ExitCode: Integer;
begin
  ProgramPath := ExpandConstant('{app}\SnowTale.exe');
  Result := True;
  if FileExists(ProgramPath) then
    Result := Exec(ProgramPath, '--quit', '', SW_HIDE, ewWaitUntilTerminated, ExitCode) and (ExitCode = 0);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  PreviousPath, Conflict: String;
begin
  Result := '';
  if RegQueryStringValue(HKCU, UninstallKey, 'InstallLocation', PreviousPath) then begin
    if CompareText(RemoveBackslashUnlessRoot(PreviousPath), ExpandConstant('{app}')) <> 0 then
      Result := 'Please uninstall the existing SnowTale installation before changing its location.'
    else if not CloseCopy() then
      Result := 'Please exit SnowTale from the notification area and retry.';
  end else begin
    Conflict := ConflictingFile();
    if Conflict <> '' then Result := 'Setup would overwrite an existing file: ' + Conflict
    else if RegKeyExists(HKCU, SettingsKey) then
      Result := 'Setup found pre-existing SnowTale settings in HKCU\' + SettingsKey + '.';
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := CloseCopy();
  if not Result then
    SuppressibleMsgBox('Please exit SnowTale from the notification area and retry.', mbError, MB_OK, IDOK);
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Command: String;
  Touched: Cardinal;
begin
  if Step <> usUninstall then Exit;
  if RegValueExists(HKCU, RunKey, StartupName) then begin
    if not RegQueryStringValue(HKCU, RunKey, StartupName, Command) then Exit;
    if CompareText(Command, ExpandConstant('"{app}\SnowTale.exe"')) <> 0 then Exit;
    RegDeleteValue(HKCU, RunKey, StartupName);
    RegDeleteValue(HKCU, ApprovalKey, StartupName);
  end else if RegQueryDWordValue(HKCU, SettingsKey, 'StartupTouched', Touched) and (Touched = 1) then
    RegDeleteValue(HKCU, ApprovalKey, StartupName);
end;
