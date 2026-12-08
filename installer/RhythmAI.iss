; Instalador de Rhythm AI para Windows (Inno Setup 6).
; Lo compila GitHub Actions: ISCC /DAppVersion=1.0.N installer\RhythmAI.iss
; Cada versión nueva se instala encima de la anterior: no hay que borrar nada.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#define BuildDir "..\build\RhythmAI_artefacts\Release"

[Setup]
; El AppId no debe cambiar nunca: es lo que hace que cada versión actualice la anterior.
AppId={{3B8E2F4A-7C1D-4E9B-A6F2-5D0C8B1E9A47}
AppName=Rhythm AI
AppVersion={#AppVersion}
AppVerName=Rhythm AI {#AppVersion}
AppPublisher=PabloAudio
DefaultDirName={autopf}\Rhythm AI
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
OutputDir=Output
OutputBaseFilename=RhythmAI-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
; Si FL Studio tiene cargado el plugin, ofrece cerrarlo para poder reemplazarlo.
CloseApplications=yes
RestartApplications=no
UninstallDisplayName=Rhythm AI
UninstallDisplayIcon={app}\Rhythm AI.exe
VersionInfoVersion={#AppVersion}

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[InstallDelete]
; Quita la versión anterior del VST3 para que no queden archivos viejos dentro.
Type: filesandordirs; Name: "{commoncf64}\VST3\Rhythm AI.vst3"

[Files]
Source: "{#BuildDir}\VST3\Rhythm AI.vst3\*"; DestDir: "{commoncf64}\VST3\Rhythm AI.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\Rhythm AI.exe"; DestDir: "{app}"; Flags: ignoreversion
; ONNX Runtime para pasar audio a MIDI (Basic Pitch); el VST3 lleva su copia dentro de la carpeta .vst3.
Source: "{#BuildDir}\Standalone\RhythmAI-onnxruntime.dll"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Rhythm AI"; Filename: "{app}\Rhythm AI.exe"

[Messages]
spanish.FinishedLabel=Rhythm AI {#AppVersion} está instalado.%n%nEl VST3 está en C:\Program Files\Common Files\VST3. Si es la primera vez, en FL Studio: Options > Manage plugins > Find more plugins. Si ya lo tenías, basta con volver a abrir FL Studio.
