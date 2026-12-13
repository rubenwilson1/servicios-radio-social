#define AppVersion "0.1.0"
[Setup]
AppId=ServiciosRadioSocial
AppName=Servicios de Radio Social
AppVersion={#AppVersion}
AppPublisher=Servicios de Radio
DefaultDirName={localappdata}\Programs\ServiciosRadioSocial
DefaultGroupName=Servicios de Radio Social
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile=..\LICENSE.txt
OutputDir=..\dist
OutputBaseFilename=ServiciosRadioSocial_Setup_Prueba_0.1.0
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\build\Release\ServiciosRadioSocial.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\Release\WebView2Loader.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\MicrosoftEdgeWebview2Setup.exe"; Flags: dontcopy
Source: "..\build\THIRD-PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Servicios de Radio Social"; Filename: "{app}\ServiciosRadioSocial.exe"

[Code]
function HasWebView2(): Boolean;
var
  V: String;
  K: String;
begin
  K := 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  Result := (RegQueryStringValue(HKCU, K, 'pv', V) and (V <> '') and (V <> '0.0.0.0')) or
    (RegQueryStringValue(HKLM32, K, 'pv', V) and (V <> '') and (V <> '0.0.0.0'));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ExitCode: Integer;
begin
  Result := '';
  if HasWebView2() then exit;
  ExtractTemporaryFile('MicrosoftEdgeWebview2Setup.exe');
  if not Exec(ExpandConstant('{tmp}\MicrosoftEdgeWebview2Setup.exe'), '/silent /install', '', SW_HIDE,
    ewWaitUntilTerminated, ExitCode) then
    Result := 'No se pudo iniciar el instalador de Microsoft Edge WebView2 Runtime.'
  else if not HasWebView2() then
    Result := 'No se instaló Microsoft Edge WebView2 Runtime. Comprueba tu conexión o instálalo desde el sitio de Microsoft antes de reintentar.';
end;
