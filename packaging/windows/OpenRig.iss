; OpenRig installer for Windows (Inno Setup 6).
;   iscc /DVersion=1.0.1 /DArtefacts=build\src\OpenRig_artefacts\Release /DOutDir=dist packaging\windows\OpenRig.iss
; Installs the VST3 and CLAP plug-ins where every DAW looks for them, and the
; standalone app with a Start menu entry. Each part can be left out.

#ifndef Version
  #define Version "0.0.0"
#endif
#ifndef Artefacts
  #define Artefacts "..\..\build\src\OpenRig_artefacts\Release"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
AppId={{6F1D5E2A-7C3B-4E8D-9A41-0B2C9E5D7F13}
AppName=OpenRig
AppVersion={#Version}
AppPublisher=OpenRig contributors
AppPublisherURL=https://github.com/naveenkash/openrig
DefaultDirName={autopf}\OpenRig
DefaultGroupName=OpenRig
DisableProgramGroupPage=yes
LicenseFile=..\..\LICENSE
OutputDir={#OutDir}
OutputBaseFilename=OpenRig-{#Version}-Windows
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=OpenRig {#Version}

[Types]
Name: "full"; Description: "Plug-ins and standalone app"
Name: "plugins"; Description: "Plug-ins only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (most DAWs)"; Types: full plugins custom
Name: "clap"; Description: "CLAP plug-in"; Types: full plugins custom
Name: "app"; Description: "Standalone app"; Types: full custom

[Files]
Source: "{#Artefacts}\VST3\OpenRig.vst3\*"; DestDir: "{commoncf64}\VST3\OpenRig.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\CLAP\OpenRig.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
Source: "{#Artefacts}\Standalone\OpenRig.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\OpenRig"; Filename: "{app}\OpenRig.exe"; Components: app
Name: "{autodesktop}\OpenRig"; Filename: "{app}\OpenRig.exe"; Components: app; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Components: app; Flags: unchecked

[Run]
Filename: "{app}\OpenRig.exe"; Description: "Start OpenRig"; Components: app; Flags: nowait postinstall skipifsilent

[Code]
// The editor draws its UI with Microsoft Edge WebView2. Windows 11 ships it
// and Windows 10 gets it through updates; warn if it's missing.
function WebView2Installed(): Boolean;
var
  Version: String;
begin
  Result :=
    (RegQueryStringValue(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', Version) and (Version <> '') and (Version <> '0.0.0.0')) or
    (RegQueryStringValue(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', Version) and (Version <> '') and (Version <> '0.0.0.0'));
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and not WebView2Installed() then
    MsgBox('OpenRig''s editor needs the Microsoft Edge WebView2 Runtime, which isn''t installed.' + #13#10 + #13#10 +
           'Get the "Evergreen Bootstrapper" from https://developer.microsoft.com/microsoft-edge/webview2/ ' +
           'and run it; OpenRig will then open normally.', mbInformation, MB_OK);
end;
