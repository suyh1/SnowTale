#ifndef AppVersion
  #define AppVersion "1.4.0"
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
DisableDirPage=auto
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
Source: "{#StageDir}\data\screensaver_bg.jpg"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "{#StageDir}\data\music\*.mp3"; DestDir: "{app}\data\music"; Flags: ignoreversion
Source: "{#StageDir}\data\WebView2Loader.dll"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "{#StageDir}\data\WebView2-*.txt"; DestDir: "{app}\data"; Flags: ignoreversion
Source: "{#StageDir}\data\interface\*"; DestDir: "{app}\data\interface"; Flags: ignoreversion recursesubdirs
Source: "{#StageDir}\data\music\*.mid"; DestDir: "{app}\data\music"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\SnowTale"; Filename: "{app}\SnowTale.exe"

[UninstallDelete]
Type: dirifempty; Name: "{app}\data\settings-browser"
Type: files; Name: "{app}\data\settings.ini"
Type: dirifempty; Name: "{app}\data"

[Run]
Filename: "{app}\SnowTale.exe"; Description: "{cm:LaunchProgram,SnowTale}"; Flags: nowait postinstall skipifsilent

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ApprovalKey = 'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run';
  StartupName = 'SnowTale.Win64';
  SettingsKey = 'Software\SnowTale.Win64';
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{CE7E8D28-2D60-4F15-90D2-EE47B26E54C1}_is1';

var
  LegacyUpgrade: Boolean;

function MediaFiles(): TArrayOfString;
begin
  Result := ['screensaver_bg.jpg', 'music\We Wish You.mp3', 'music\Jingle Bells.mp3',
    'music\Deck the Halls B.mp3', 'music\Silent Night.mp3', 'music\Dance Of The Sugar Plum Fairies.mp3',
    'music\winter.mid', 'music\spring.mid', 'music\summer.mid', 'music\autumn.mid'];
end;

function DataConflict(): String;
var
  Files: TArrayOfString;
  I: Integer;
begin
  Files := MediaFiles();
  SetArrayLength(Files, GetArrayLength(Files) + 1);
  Files[GetArrayLength(Files) - 1] := 'settings.ini';
  for I := 0 to GetArrayLength(Files) - 1 do begin
    Result := ExpandConstant('{app}\data\') + Files[I];
    if FileExists(Result) or DirExists(Result) then Exit;
  end;
  Result := '';
end;

function InterfaceConflict(): String;
var
  Files: TArrayOfString;
  I: Integer;
begin
  Result := ExpandConstant('{app}\data\interface');
  if FileExists(Result) then Exit;
  Files := ['interface\index.html', 'interface\settings.js', 'interface\motion.js', 'interface\settings.css',
    'interface\aurora.jpg', 'WebView2Loader.dll', 'WebView2-LICENSE.txt', 'WebView2-NOTICE.txt',
    'settings-browser\.snowtale'];
  for I := 0 to GetArrayLength(Files) - 1 do begin
    Result := ExpandConstant('{app}\data\') + Files[I];
    if FileExists(Result) or DirExists(Result) then Exit;
  end;
  Result := '';
end;

function ConflictingFile(): String;
var
  Files: TArrayOfString;
  I: Integer;
begin
  Files := ['SnowTale.exe', 'LICENSE', 'IAccessible2-LICENSE.txt', 'README.md'];
  for I := 0 to GetArrayLength(Files) - 1 do begin
    Result := ExpandConstant('{app}\') + Files[I];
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
  PreviousPath, VersionText, Conflict: String;
  Version: Int64;
  Installed, ExistingInterface: Boolean;
begin
  Result := '';
  LegacyUpgrade := False;
  ExistingInterface := False;
  Installed := RegQueryStringValue(HKCU, UninstallKey, 'InstallLocation', PreviousPath);
  if Installed then begin
    if CompareText(RemoveBackslashUnlessRoot(PreviousPath), ExpandConstant('{app}')) <> 0 then begin
      Result := 'Please uninstall the existing SnowTale installation before changing its location.';
      Exit;
    end;
    if RegQueryStringValue(HKCU, UninstallKey, 'DisplayVersion', VersionText) and
      StrToVersion(VersionText, Version) then begin
      LegacyUpgrade := Version < PackVersionComponents(1, 3, 0, 0);
      ExistingInterface := Version >= PackVersionComponents(1, 4, 0, 0);
    end;
  end;
  Conflict := '';
  if not Installed then Conflict := ConflictingFile();
  if (Conflict = '') and (not Installed or LegacyUpgrade) then Conflict := DataConflict();
  if (Conflict = '') and not ExistingInterface then Conflict := InterfaceConflict();
  if Conflict <> '' then
    Result := 'Setup would overwrite an existing file: ' + Conflict
  else if Installed and not CloseCopy() then
    Result := 'Please exit SnowTale from the notification area and retry.';
end;

procedure CurStepChanged(Step: TSetupStep);
var
  ExitCode, I: Integer;
  Files: TArrayOfString;
  OldFile: String;
begin
  if Step <> ssPostInstall then Exit;
  if not Exec(ExpandConstant('{app}\SnowTale.exe'), '--init-settings', '', SW_HIDE,
              ewWaitUntilTerminated, ExitCode) or (ExitCode <> 0) then
    RaiseException('Could not initialize data\settings.ini. Check the installation folder permissions.');
  if LegacyUpgrade then begin
    Files := MediaFiles();
    for I := 0 to GetArrayLength(Files) - 1 do begin
      OldFile := ExpandConstant('{app}\assets\') + Files[I];
      try
        if FileExists(OldFile) and
           (GetSHA256OfFile(OldFile) = GetSHA256OfFile(ExpandConstant('{app}\data\') + Files[I])) then
          DeleteFile(OldFile);
      except
        Log('Keeping old media file: ' + OldFile);
      end;
    end;
    RemoveDir(ExpandConstant('{app}\assets\music'));
    RemoveDir(ExpandConstant('{app}\assets'));
    RegDeleteKeyIncludingSubkeys(HKCU, SettingsKey);
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := CloseCopy();
  if not Result then
    SuppressibleMsgBox('Please exit SnowTale from the notification area and retry.', mbError, MB_OK, IDOK);
end;

procedure RemoveSettingsCache();
var
  Marker, Cache: String;
  Attempt: Integer;
begin
  Marker := ExpandConstant('{app}\data\settings-browser\.snowtale');
  if not FileExists(Marker) then Exit;
  Cache := ExpandConstant('{app}\data\settings-browser\EBWebView');
  { The runtime can hold profile files briefly after the host has exited. }
  for Attempt := 1 to 40 do begin
    if not DirExists(Cache) then Break;
    DelTree(Cache, True, True, True);
    if DirExists(Cache) then Sleep(125);
  end;
  if DirExists(Cache) then
    Log('The settings cache is still in use: ' + Cache)
  else
    DeleteFile(Marker);
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Command: String;
begin
  if Step <> usUninstall then Exit;
  RemoveSettingsCache();
  if RegValueExists(HKCU, RunKey, StartupName) then begin
    if not RegQueryStringValue(HKCU, RunKey, StartupName, Command) then Exit;
    if CompareText(Command, ExpandConstant('"{app}\SnowTale.exe"')) <> 0 then Exit;
    RegDeleteValue(HKCU, RunKey, StartupName);
    RegDeleteValue(HKCU, ApprovalKey, StartupName);
  end else if GetIniInt('SnowTale', 'StartupTouched', 0, 0, 1, ExpandConstant('{app}\data\settings.ini')) = 1 then
    RegDeleteValue(HKCU, ApprovalKey, StartupName);
end;
