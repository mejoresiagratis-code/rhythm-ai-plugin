; Instalador de Rhythm AI 2 para Windows (Inno Setup 6).
; Lo compila GitHub Actions: ISCC /DAppVersion=2.0.N installer\RhythmAI2.iss
; Convive con Rhythm AI 1 (otro AppId, otra carpeta, otro VST3). Cada 2.0 nueva se instala encima de la anterior.

#ifndef AppVersion
  #define AppVersion "2.0.0"
#endif
#define BuildDir "..\build\RhythmAI_artefacts\Release"

[Setup]
; El AppId no debe cambiar nunca: es lo que hace que cada 2.0 actualice la anterior.
; Es distinto del de Rhythm AI 1 (3B8E2F4A-...) para que las dos convivan.
AppId={{9D4C71E2-5A3B-4F86-B0D9-2E7A6C1F8B53}
AppName=Rhythm AI 2
AppVersion={#AppVersion}
AppVerName=Rhythm AI 2 {#AppVersion}
AppPublisher=PabloAudio
DefaultDirName={autopf}\Rhythm AI 2
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
OutputDir=Output
OutputBaseFilename=RhythmAI2-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
; Si FL Studio tiene cargado el plugin, ofrece cerrarlo para poder reemplazarlo.
CloseApplications=yes
RestartApplications=no
UninstallDisplayName=Rhythm AI 2
UninstallDisplayIcon={app}\Rhythm AI 2.exe
VersionInfoVersion={#AppVersion}

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[InstallDelete]
; Quita la versión anterior del VST3 para que no queden archivos viejos dentro.
Type: filesandordirs; Name: "{commoncf64}\VST3\Rhythm AI 2.vst3"

[Files]
Source: "{#BuildDir}\VST3\Rhythm AI 2.vst3\*"; DestDir: "{commoncf64}\VST3\Rhythm AI 2.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\Rhythm AI 2.exe"; DestDir: "{app}"; Flags: ignoreversion
; Puente MIDI de FL Link (#28): el plugin lo arranca si FL ya tiene abiertos los puertos FLStudioMCP.
Source: "{#BuildDir}\Standalone\RAIPuenteMidi.exe"; DestDir: "{app}"; Flags: ignoreversion
; ONNX Runtime para pasar audio a MIDI (Basic Pitch); el VST3 lleva su copia dentro de la carpeta .vst3.
Source: "{#BuildDir}\Standalone\RhythmAI-onnxruntime.dll"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Rhythm AI 2"; Filename: "{app}\Rhythm AI 2.exe"

[Messages]
spanish.FinishedLabel=Rhythm AI 2 {#AppVersion} está instalado. Rhythm AI 1 sigue instalado para tus proyectos viejos.%n%nEl VST3 está en C:\Program Files\Common Files\VST3. Si es la primera vez, en FL Studio: Options > Manage plugins > Find more plugins. Si ya tenías una 2.0, basta con volver a abrir FL Studio.
