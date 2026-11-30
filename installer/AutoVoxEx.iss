; Instalador de AutoVoxEx (VST3 de 64 bits). Se compila con Inno Setup en GitHub Actions.
; Version completa:  ISCC installer\AutoVoxEx.iss
; Version DEMO:      ISCC /DDEMO installer\AutoVoxEx.iss

#ifdef DEMO
  #define MyAppName "AutoVoxEx Demo"
  #define MyBundle  "AutoVoxEx Demo.vst3"
  #define MyOutput  "AutoVoxEx-Demo-Setup"
  #define MyAppId   "{{D41E7B63-8A2C-4F19-B5E0-6C7A9F3D2E18}"
  #define MyFinish  "AutoVoxEx Demo se ha instalado. Tienes 3 dias de prueba desde el primer uso. Abre FL Studio, Options - Manage plugins - Find installed plugins, y busca AutoVoxEx Demo en Effects."
#else
  #define MyAppName "AutoVoxEx"
  #define MyBundle  "AutoVoxEx.vst3"
  #define MyOutput  "AutoVoxEx-Setup"
  #define MyAppId   "{{B7F3C1A2-5D4E-4C8B-9A61-3E2F7D9A1C55}"
  #define MyFinish  "AutoVoxEx se ha instalado. Abre FL Studio, Options - Manage plugins - Find installed plugins, y busca AutoVoxEx en Effects."
#endif
#define MyAppVersion "1.0.0"

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=AutoVoxEx
CreateAppDir=no
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename={#MyOutput}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Messages]
FinishedLabel={#MyFinish}

[Files]
Source: "..\build\AutoVoxEx_artefacts\Release\VST3\{#MyBundle}\*"; DestDir: "{commoncf64}\VST3\{#MyBundle}"; Flags: ignoreversion recursesubdirs createallsubdirs
