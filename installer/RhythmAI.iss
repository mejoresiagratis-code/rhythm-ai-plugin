; Instalador de Rhythm AI (Rhythm AI 2) para Windows (Inno Setup 6).
; Lo compila GitHub Actions: ISCC /DAppVersion=2.0.N installer\RhythmAI.iss
; Plan original (ADR 0009): un solo Rhythm AI. Cada versión, también la 2, se instala encima de la anterior.

#ifndef AppVersion
  #define AppVersion "2.0.0"
#endif
#define BuildDir "..\build\RhythmAI_artefacts\Release"

[Setup]
; El AppId no debe cambiar nunca: es lo que hace que cada versión actualice la anterior (también la 1).
AppId={{3B8E2F4A-7C1D-4E9B-A6F2-5D0C8B1E9A47}
AppName=Rhythm AI 2
AppVersion={#AppVersion}
AppVerName=Rhythm AI 2 {#AppVersion}
AppPublisher=PabloAudio
DefaultDirName={autopf}\Rhythm AI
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
UninstallDisplayIcon={app}\Rhythm AI.exe
VersionInfoVersion={#AppVersion}

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[InstallDelete]
; Quita la versión anterior del VST3 para que no queden archivos viejos dentro.
Type: filesandordirs; Name: "{commoncf64}\VST3\Rhythm AI.vst3"
; La 2.0.22 se instaló como "Rhythm AI 2.vst3": se quita para que FL no vea dos plugins iguales.
Type: filesandordirs; Name: "{commoncf64}\VST3\Rhythm AI 2.vst3"
Type: files; Name: "{app}\Rhythm AI 2.exe"
Type: files; Name: "{autoprograms}\Rhythm AI 2.lnk"

[Files]
; El VST3 se llama "Rhythm AI" como el de la 1 (FL busca los plugins de un proyecto por su nombre).
Source: "{#BuildDir}\VST3\Rhythm AI.vst3\*"; DestDir: "{commoncf64}\VST3\Rhythm AI.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone (opcional para FL): el VST3 lleva dentro todo lo que necesita.
Source: "{#BuildDir}\Standalone\Rhythm AI.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\Standalone\RAIPuenteMidi.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\Standalone\RhythmAI-onnxruntime.dll"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Rhythm AI 2"; Filename: "{app}\Rhythm AI.exe"

[Messages]
spanish.FinishedLabel=Rhythm AI 2 {#AppVersion} está instalado, en lugar de la versión anterior (también de la 1). Tus proyectos de la 1 abren con la 2.%n%nEl VST3 está en C:\Program Files\Common Files\VST3. En FL aparece como "Rhythm AI". Abre FL Studio; si no lo ve, Options > Manage plugins > Find more plugins.
