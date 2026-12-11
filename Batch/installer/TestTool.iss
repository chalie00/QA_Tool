; ============================================================================
;  TestTool installer (Inno Setup 6)
;  Normally compiled by Batch\build.bat. Defines passed with /D:
;    SourceDir   Staged application folder (TestTool.exe + DLLs)       [required]
;    OutputDir   Folder for the generated setup .exe                  [required]
;    InstallMode admin | user                                          [default admin]
;    AppVersion  Version string                                        [default 1.0.0]
;    IconFile    Setup and installed shortcut icon (.ico)              [optional]
;    VCRedist    Path to vc_redist.x64.exe (admin + MSVC build only)   [optional]
;    VCVersion   Full bundled runtime version (e.g. 14.44.35211.0)    [with VCRedist]
; ============================================================================

#ifndef SourceDir
  #error SourceDir is not defined
#endif
#ifndef OutputDir
  #error OutputDir is not defined
#endif
#ifndef InstallMode
  #define InstallMode "admin"
#endif
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifdef VCRedist
  #ifndef VCVersion
    #error VCVersion is required with VCRedist
  #endif
  #if InstallMode != "admin"
    #error VCRedist requires the admin installer
  #endif
#endif

#define AppName "TestTool"
#define AppPublisher "TBT"
#define AppExe "TestTool.exe"
#ifdef IconFile
  #define ShortcutIcon "TBT_LOGO.ico"
#else
  #define ShortcutIcon AppExe
#endif

#if InstallMode == "admin"
  ; Admin: install under C:\ (system drive) for all users.
  #define AppIdGuid "{{6F1D2C83-4B7A-4E39-9C51-2D8E0A7B4C11}"
  #define DefaultDir "{sd}\TestTool"
  #define Privileges "admin"
  #define ModeName "Admin"
#elif InstallMode == "user"
  ; User: install under %LOCALAPPDATA%\Programs without admin rights.
  #define AppIdGuid "{{A3E85B27-9D04-4C6F-8B12-7F5C3E9A0D22}"
  #define DefaultDir "{localappdata}\Programs\TestTool"
  #define Privileges "lowest"
  #define ModeName "User"
#else
  #error InstallMode must be "admin" or "user"
#endif

[Setup]
AppId={#AppIdGuid}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={#DefaultDir}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired={#Privileges}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=TestTool_Setup_{#ModeName}_{#AppVersion}
#ifdef IconFile
SetupIconFile={#IconFile}
#endif
UninstallDisplayIcon={app}\{#AppExe}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
#if FileExists(CompilerPath + "Languages\Korean.isl")
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"
#endif

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
#ifdef VCRedist
; Extract prerequisites before copying the application; keep first for solid compression.
Source: "{#VCRedist}"; DestName: "vc_redist.x64.exe"; Flags: dontcopy
#endif
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef IconFile
Source: "{#IconFile}"; DestDir: "{app}"; DestName: "TBT_LOGO.ico"; Flags: ignoreversion
#endif

[Dirs]
#if InstallMode == "admin"
; The app stores Config/Captures/Recordings in {app}\Data when writable.
; Grant normal users write access so it does not fall back to AppData.
Name: "{app}\Data"; Permissions: users-modify
#else
Name: "{app}\Data"
#endif

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; IconFilename: "{app}\{#ShortcutIcon}"; IconIndex: 0
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; IconFilename: "{app}\{#ShortcutIcon}"; IconIndex: 0; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent runasoriginaluser; Check: CanLaunchApp

[Code]
#ifdef VCRedist
const
  VCKey = 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64';

var
  RuntimeNeedsRestart: Boolean;

function VCInstalledIn(RootKey: Integer): Boolean;
var
  Installed, Major, Minor, Build, Revision: Cardinal;
  RequiredVersion: Int64;
begin
  Result := False;
  if not StrToVersion('{#VCVersion}', RequiredVersion) then Exit;
  if RegQueryDWordValue(RootKey, VCKey, 'Installed', Installed) and (Installed = 1) and
     RegQueryDWordValue(RootKey, VCKey, 'Major', Major) and
     RegQueryDWordValue(RootKey, VCKey, 'Minor', Minor) and
     RegQueryDWordValue(RootKey, VCKey, 'Bld', Build) and
     RegQueryDWordValue(RootKey, VCKey, 'Rbld', Revision) then
    Result := ComparePackedVersion(PackVersionComponents(Major, Minor, Build, Revision),
                                   RequiredVersion) >= 0;
end;

{ True when the VC++ 2015-2022+ x64 runtime is missing or older than the build toolset. }
function VCRedistNeeded: Boolean;
begin
  Result := not (VCInstalledIn(HKLM64) or VCInstalledIn(HKLM32));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ExitCode: Integer;
begin
  Result := '';
  if not VCRedistNeeded then Exit;
  ExtractTemporaryFile('vc_redist.x64.exe');
  WizardForm.StatusLabel.Caption := 'Installing Microsoft Visual C++ Redistributable...';
  if not Exec(ExpandConstant('{tmp}\vc_redist.x64.exe'),
              '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ExitCode) then
  begin
    Result := Format('Could not start Visual C++ runtime setup (error %d).', [ExitCode]);
    Exit;
  end;
  Log(Format('Visual C++ runtime setup returned %d.', [ExitCode]));
  if (ExitCode = 3010) or (ExitCode = 1641) then
    RuntimeNeedsRestart := True
  else if ExitCode <> 0 then
  begin
    Result := Format('Visual C++ runtime setup failed (error %d).', [ExitCode]);
    Exit;
  end;
  if not VCRedistNeeded then Exit;
  Result := 'The required Visual C++ runtime is not available. Restart Windows and run Setup again.';
  NeedsRestart := RuntimeNeedsRestart;
end;

function NeedRestart: Boolean;
begin
  Result := RuntimeNeedsRestart;
end;
#endif

function CanLaunchApp: Boolean;
begin
#ifdef VCRedist
  Result := not RuntimeNeedsRestart;
#else
  Result := True;
#endif
end;
