; Installer di Essenza Base (Inno Setup 6). Non si lancia da solo: lo prepara e lo compila installer\crea.ps1,
; che mette tutto quello che serve in installer\stage e passa la versione con /DVersione=...

#ifndef Versione
  #define Versione "1.1.0"
#endif

[Setup]
AppId={{6E9B1D52-7C1A-4B5E-9F0A-3C5D2E8B41A7}
AppName=Essenza Base
AppVersion={#Versione}
AppVerName=Essenza Base {#Versione}
AppPublisher=Fabio
DefaultDirName={autopf}\Essenza Base
DefaultGroupName=Essenza Base
DisableProgramGroupPage=yes
OutputDir=uscita
OutputBaseFilename=EssenzaBase-Setup-{#Versione}
SetupIconFile=stage\icon.ico
UninstallDisplayIcon={app}\Essenza.exe
LicenseFile=stage\LICENSE.txt
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
; I plugin vanno nella cartella comune dei VST3, che vuole l'amministratore.
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes

[Languages]
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"

[Tasks]
Name: "claude";      Description: "Collega a Claude Desktop (solo se è già installato)"; Flags: unchecked
Name: "desktopicon"; Description: "Icona sul desktop"; Flags: unchecked

[Files]
Source: "stage\Essenza.exe";       DestDir: "{app}"; Flags: ignoreversion
Source: "stage\essenza-mcp.exe";   DestDir: "{app}"; Flags: ignoreversion
Source: "stage\LICENSE.txt";       DestDir: "{app}"; Flags: ignoreversion
Source: "stage\mappe\*";           DestDir: "{app}\mappe";   Flags: ignoreversion recursesubdirs
Source: "stage\modelli\*";         DestDir: "{app}\modelli"; Flags: ignoreversion recursesubdirs
Source: "stage\ai\*";              DestDir: "{app}\ai";      Flags: ignoreversion recursesubdirs createallsubdirs
Source: "stage\manuali\*";         DestDir: "{app}\manuali"; Flags: ignoreversion recursesubdirs
; I .vst3 sono cartelle: si copiano intere.
Source: "stage\VST3\*";            DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Registry]
; Il ponte essenza-mcp.exe trova Essenza da qui quando gira da un'altra cartella.
Root: HKLM; Subkey: "Software\Essenza Base"; ValueType: string; ValueName: "Cartella"; ValueData: "{app}"; Flags: uninsdeletekey

[Icons]
Name: "{group}\Essenza Base";                       Filename: "{app}\Essenza.exe"
Name: "{group}\Manuali di Essenza Base";            Filename: "{app}\manuali"
Name: "{group}\Collega Essenza a Claude Desktop";   Filename: "{app}\ai\collega-claude.cmd"; WorkingDir: "{app}\ai"
Name: "{group}\Disinstalla Essenza Base";           Filename: "{uninstallexe}"
Name: "{autodesktop}\Essenza Base";                 Filename: "{app}\Essenza.exe"; Tasks: desktopicon

[Run]
; La configurazione di Claude sta nel profilo dell'utente: si scrive come l'utente, non come amministratore.
Filename: "powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -File ""{app}\ai\configura-claude.ps1"" -Ponte ""{app}\essenza-mcp.exe"""; \
    Flags: runhidden runasoriginaluser; Tasks: claude; StatusMsg: "Collego Essenza a Claude Desktop..."
Filename: "{app}\manuali\Installazione.pdf"; Description: "Apri il manuale di installazione"; Flags: postinstall shellexec skipifsilent unchecked runasoriginaluser
Filename: "{app}\Essenza.exe"; Description: "Avvia Essenza Base"; Flags: postinstall nowait skipifsilent runasoriginaluser

[UninstallDelete]
Type: dirifempty; Name: "{app}"
