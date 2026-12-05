; Windows installer of Ritournelle (Inno Setup 6.3 or later).
; Not to be compiled by hand: package_windows.ps1 prepares the files and passes the version.
;
; Behaviour wanted for anyone:
;  - first installation: one page, the choice of the folder (Program Files by default), then "Install";
;    administrator rights are asked (Program Files);
;  - Ritournelle already installed: updated in the same place without any question, closed if it is open,
;    the old program files removed (the settings, kept elsewhere, stay);
;  - at the end, Ritournelle starts.
; The installer speaks the language of Windows when Inno Setup has it (English otherwise).

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef AppLabel
  #define AppLabel "dev"
#endif
#ifndef FileLabel
  #define FileLabel "dev"
#endif
#ifndef DistDir
  #define DistDir "..\dist\Ritournelle"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

[Setup]
; FIXED identifier: it is what makes a new version update the old one. Never change it.
AppId={{9BCFCB6E-ED69-4562-8CB2-BCF77FC9B0D5}
AppName=Ritournelle
AppVersion={#AppVersion}
AppVerName=Ritournelle {#AppLabel}
AppPublisher=Ritournelle
AppPublisherURL=https://github.com/Luigi084/Ritournelle
AppSupportURL=https://github.com/Luigi084/Ritournelle/issues
AppUpdatesURL=https://github.com/Luigi084/Ritournelle/releases
VersionInfoVersion={#AppVersion}.0
VersionInfoProductTextVersion={#AppLabel}
DefaultDirName={autopf}\Ritournelle
UsePreviousAppDir=yes
DisableDirPage=auto
DisableProgramGroupPage=yes
DisableReadyPage=yes
DisableWelcomePage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
CloseApplications=force
RestartApplications=no
OutputDir={#OutputDir}
OutputBaseFilename=Ritournelle-Setup-{#FileLabel}
SetupIconFile=..\src\resources\icons\ritournelle.ico
UninstallDisplayIcon={app}\ritournelle.exe
UninstallDisplayName=Ritournelle
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ShowLanguageDialog=auto

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"

[CustomMessages]
en.OwnFolder=This folder already contains other files (or it is the root of a drive).%nRitournelle will be installed in its own sub-folder:
fr.OwnFolder=Ce dossier contient déjà d'autres fichiers (ou c'est la racine d'un disque).%nRitournelle sera installé dans son propre sous-dossier :
de.OwnFolder=Dieser Ordner enthält bereits andere Dateien (oder ist das Stammverzeichnis eines Laufwerks).%nRitournelle wird in einem eigenen Unterordner installiert:
es.OwnFolder=Esta carpeta ya contiene otros archivos (o es la raíz de una unidad).%nRitournelle se instalará en su propia subcarpeta:
it.OwnFolder=Questa cartella contiene già altri file (o è la radice di un'unità).%nRitournelle verrà installato in una propria sottocartella:
ptbr.OwnFolder=Esta pasta já contém outros arquivos (ou é a raiz de uma unidade).%nO Ritournelle será instalado em sua própria subpasta:
ru.OwnFolder=В этой папке уже есть другие файлы (или это корень диска).%nRitournelle будет установлен в собственную подпапку:
ja.OwnFolder=このフォルダーには既に他のファイルがあります（またはドライブのルートです）。%nRitournelle は専用のサブフォルダーにインストールされます:
en.StartIt=Start Ritournelle
fr.StartIt=Lancer Ritournelle
de.StartIt=Ritournelle starten
es.StartIt=Iniciar Ritournelle
it.StartIt=Avvia Ritournelle
ptbr.StartIt=Iniciar o Ritournelle
ru.StartIt=Запустить Ritournelle
ja.StartIt=Ritournelle を起動

[InstallDelete]
; Clean update: the old program is removed before the new one is copied (a library that no longer exists
; must not stay behind). Only the program's own files (never "{app}\*"): the folder is the user's choice.
Type: files; Name: "{app}\ritournelle.exe"
Type: files; Name: "{app}\*.dll"
Type: files; Name: "{app}\qt.conf"
Type: filesandordirs; Name: "{app}\platforms"
Type: filesandordirs; Name: "{app}\imageformats"
Type: filesandordirs; Name: "{app}\styles"
Type: filesandordirs; Name: "{app}\generic"
Type: filesandordirs; Name: "{app}\networkinformation"
Type: filesandordirs; Name: "{app}\tls"
Type: filesandordirs; Name: "{app}\iconengines"
Type: filesandordirs; Name: "{app}\translations"

[Files]
Source: "{#DistDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Ritournelle"; Filename: "{app}\ritournelle.exe"
Name: "{autodesktop}\Ritournelle"; Filename: "{app}\ritournelle.exe"

[Run]
Filename: "{app}\ritournelle.exe"; Description: "{cm:StartIt}"; Flags: nowait postinstall

[Code]
// Folder chosen: neither the root of a drive, nor a folder that already holds something else than Ritournelle.
// In those cases Ritournelle goes in a sub-folder "Ritournelle" (updates never touch other files).
function NextButtonClick(CurPageID: Integer): Boolean;
var
  Dir: String;
  FindRec: TFindRec;
  NotEmpty: Boolean;
begin
  Result := True;
  if CurPageID <> wpSelectDir then Exit;
  Dir := RemoveBackslashUnlessRoot(WizardDirValue);
  if FileExists(AddBackslash(Dir) + 'ritournelle.exe') then Exit;
  NotEmpty := False;
  if DirExists(Dir) then
    if FindFirst(AddBackslash(Dir) + '*', FindRec) then
    try
      repeat
        if (FindRec.Name <> '.') and (FindRec.Name <> '..') then NotEmpty := True;
      until NotEmpty or not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  if (Length(RemoveBackslash(Dir)) <= 2) or NotEmpty then
  begin
    WizardForm.DirEdit.Text := AddBackslash(Dir) + 'Ritournelle';
    MsgBox(ExpandConstant('{cm:OwnFolder}') + #13#10#13#10 + WizardForm.DirEdit.Text, mbInformation, MB_OK);
    Result := False;
  end;
end;
