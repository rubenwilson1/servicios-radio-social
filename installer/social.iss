#define AppVersion "0.2.0"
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
OutputBaseFilename=ServiciosRadioSocial_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\build\ServiciosRadioSocial.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\MicrosoftEdgeWebview2Setup.exe"; Flags: dontcopy
Source: "..\build\THIRD-PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Servicios de Radio Social"; Filename: "{app}\ServiciosRadioSocial.exe"
Name: "{userdesktop}\Servicios de Radio Social"; Filename: "{app}\ServiciosRadioSocial.exe"
