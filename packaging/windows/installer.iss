; Tumon installer (Inno Setup 6). Build the native code first (docs/building.md), then:
;   ISCC.exe /DBuildDir=<folder with Tumon.exe> packaging\windows\installer.iss
; The result is packaging\windows\Output\Tumon-Setup-<version>.exe (not code-signed yet).
;
; What it does: copies Tumon to C:\Program Files\Tumon (the Windows Frame Server must be able to read the DLL there),
; registers the camera source, adds "Tumon Camera" as a permanent camera, and creates a Start menu entry.
; Uninstalling reverses all of it.

#ifndef BuildDir
  #define BuildDir "..\..\cpp\build\Release"
#endif
#define AppVersion "0.10.0"

[Setup]
AppId={{585A3B91-543E-4E6B-A372-AF5326F5738A}
AppName=Tumon
AppVersion={#AppVersion}
AppPublisher=SkillsHUB Electronics
AppPublisherURL=https://github.com/khoirulabdulloh/tumon
AppSupportURL=https://github.com/khoirulabdulloh/tumon/issues
DefaultDirName={autopf}\Tumon
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; The virtual camera API exists from Windows 11 (build 22000).
MinVersion=10.0.22000
LicenseFile=..\..\LICENSE
OutputDir=Output
OutputBaseFilename=Tumon-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
AppMutex=Local\TumonApp
UninstallDisplayIcon={app}\Tumon.exe
SetupIconFile=..\..\cpp\app\tumon.ico

[Tasks]
Name: desktopicon; Description: "Create a &desktop shortcut"; Flags: unchecked

[Files]
Source: "{#BuildDir}\Tumon.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\tumon_source.dll"; DestDir: "{app}"; Flags: ignoreversion regserver 64bit
Source: "{#BuildDir}\tumon_vcam_ctl.exe"; DestDir: "{app}"; Flags: ignoreversion
; Qt (LGPL v3), used by Tumon.exe only, and the Visual C++ runtime it needs. Listed so that a build without them
; fails here. The licence texts come from Qt's source package (docs\releasing.md).
Source: "{#BuildDir}\Qt6Core.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\Qt6Gui.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\Qt6Widgets.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\platforms\qwindows.dll"; DestDir: "{app}\platforms"; Flags: ignoreversion
Source: "{#BuildDir}\styles\qmodernwindowsstyle.dll"; DestDir: "{app}\styles"; Flags: ignoreversion
Source: "{#BuildDir}\msvcp140*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\vcruntime140*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\qt\LGPL-3.0-only.txt"; DestDir: "{app}"; DestName: "Qt-LICENSE-LGPL-3.0.txt"; Flags: ignoreversion
Source: "..\qt\GPL-3.0-only.txt"; DestDir: "{app}"; DestName: "Qt-LICENSE-GPL-3.0.txt"; Flags: ignoreversion
; The third-party parts inside Qt and their notices.
Source: "{#BuildDir}\Qt-components.spdx"; DestDir: "{app}"; Flags: ignoreversion
; FFmpeg (LGPL) for network cameras, used by Tumon.exe only. Listed by name so a build without it fails here.
Source: "{#BuildDir}\avutil-61.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\avcodec-63.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\avformat-63.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\swscale-10.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\FFmpeg-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
; Background effects: ONNX Runtime (MIT, loaded by Tumon.exe only when used) and the person segmentation model
; (MediaPipe, Apache 2.0). Listed by name so a build without them fails here.
Source: "{#BuildDir}\onnxruntime.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\selfie_segmentation_landscape.onnx"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\ONNXRuntime-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\ONNXRuntime-ThirdPartyNotices.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\ai\Apache-2.0.txt"; DestDir: "{app}"; DestName: "Model-LICENSE-Apache-2.0.txt"; Flags: ignoreversion
; JPEG pictures as a virtual background.
Source: "{#BuildDir}\imageformats\qjpeg.dll"; DestDir: "{app}\imageformats"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\PRIVACY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Tumon"; Filename: "{app}\Tumon.exe"
Name: "{autodesktop}\Tumon"; Filename: "{app}\Tumon.exe"; Tasks: desktopicon

[Registry]
; "Open Tumon when I sign in" is written by the app; remove it when uninstalling.
; ISCC warns about this (UsedUserAreasWarning): HKCU here is the account that elevated the uninstaller. If someone
; else's administrator password was used, the other user's entry stays behind; it then points to a missing file and does
; nothing. Accepted for 0.1.0.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "Tumon"; Flags: dontcreatekey uninsdeletevalue

[UninstallDelete]
; Setup only removes folders it created itself. If C:\Program Files\Tumon already existed (an earlier test install),
; it would stay behind, empty.
Type: dirifempty; Name: "{app}"

[Run]
Filename: "{app}\tumon_vcam_ctl.exe"; Parameters: "install"; StatusMsg: "Adding Tumon Camera..."; Flags: runhidden waituntilterminated
; Started through Explorer so Tumon never runs as administrator, even if Setup was launched from an administrator
; shell ("runasoriginaluser" does not help then). An elevated window is hard to use with a screen reader.
Filename: "{win}\explorer.exe"; Parameters: """{app}\Tumon.exe"""; Description: "Open Tumon"; Flags: nowait postinstall skipifsilent

[Code]
// The Windows Frame Server keeps the camera DLL loaded; stop it briefly so the file can be replaced or deleted.
procedure RunHidden(const FileName, Parameters: String);
var
  ResultCode: Integer;
begin
  Exec(FileName, Parameters, '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;

procedure StopFrameServer;
begin
  RunHidden(ExpandConstant('{sys}\net.exe'), 'stop FrameServerMonitor /y');
  RunHidden(ExpandConstant('{sys}\net.exe'), 'stop FrameServer /y');
end;

procedure StartFrameServer;
begin
  RunHidden(ExpandConstant('{sys}\net.exe'), 'start FrameServer');
  RunHidden(ExpandConstant('{sys}\net.exe'), 'start FrameServerMonitor');
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if FileExists(ExpandConstant('{app}\tumon_source.dll')) then
    StopFrameServer;
  Result := '';
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    StartFrameServer;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    // Remove the camera while the DLL is still there, then release the file.
    RunHidden(ExpandConstant('{app}\tumon_vcam_ctl.exe'), 'remove');
    StopFrameServer;
  end;
  if CurUninstallStep = usPostUninstall then
    StartFrameServer;
end;
