; Instalador de AutoVoxEx (VST3 de 64 bits). Se compila con Inno Setup en GitHub Actions.
#define MyAppName "AutoVoxEx"
#define MyAppVersion "1.0.0"

[Setup]
AppId={{B7F3C1A2-5D4E-4C8B-9A61-3E2F7D9A1C55}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=AutoVoxEx
CreateAppDir=no
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=AutoVoxEx-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Messages]
FinishedLabel=AutoVoxEx se ha instalado. Abre FL Studio, Options - Manage plugins - Find installed plugins, y busca AutoVoxEx en Effects.

[Files]
Source: "..\build\AutoVoxEx_artefacts\Release\VST3\AutoVoxEx.vst3\*"; DestDir: "{commoncf64}\VST3\AutoVoxEx.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
