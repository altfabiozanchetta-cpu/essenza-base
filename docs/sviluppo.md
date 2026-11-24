# Compilare e modificare Essenza Base

Per chi vuole adattarla: aggiungere un comando, cambiare l'interfaccia, fare un plugin nuovo. Non serve
per usarla: per quello c'è l'installer.

Il modo più comodo di lavorarci è con un'AI che scrive codice (Claude Code o simili) aperta nella cartella del
repository: il file `CLAUDE.md` le spiega l'architettura, le regole e i trucchi trovati durante lo sviluppo.

## Cosa installare

| Programma | Perché | Dove |
|---|---|---|
| **Visual Studio 2022** (anche Build Tools, gratuiti) con il carico di lavoro **Sviluppo di applicazioni desktop con C++** | Il compilatore MSVC | visualstudio.microsoft.com |
| **CMake** 3.22 o più recente | Prepara la compilazione | `winget install Kitware.CMake` |
| **Ninja** | Compila in parallelo | `winget install Ninja-build.Ninja` |
| **Git** | Scaricare il sorgente | `winget install Git.Git` |
| **Inno Setup 6** (solo per fare l'installer) | Crea il setup | `winget install JRSoftware.InnoSetup` |

## Scaricare il sorgente

```powershell
git clone --recurse-submodules <indirizzo del repository> essenza-base
```

Tracktion Engine porta con sé JUCE come sottomodulo con un indirizzo SSH (`git@github.com:...`). Se non hai una
chiave SSH su GitHub il clone di JUCE fallisce: dì a Git di usare HTTPS e riprova.

```powershell
git config --global url."https://github.com/".insteadOf git@github.com:
git submodule update --init --recursive
```

## Compilare

```powershell
cd essenza-base
.\build.ps1          # Release
.\build.ps1 -Avvia   # compila e avvia
.\build.ps1 -Debug   # Debug
```

La prima volta ci vogliono 10-20 minuti (il motore e JUCE sono grandi), poi pochi secondi per i cambi.
`build.ps1` trova da solo il compilatore di Visual Studio, compila Essenza, il ponte `essenza-mcp.exe` e gli
nove plugin, e copia i `.vst3` in `Documenti\Essenza\VST3`, dove Essenza li cerca oltre alle cartelle di sistema.

Prima di ricompilare chiudi Essenza: con l'exe aperto il linker non può sovrascriverlo.

## Fare l'installer

```powershell
.\installer\crea.ps1
```

Compila in Release, genera i PDF dei manuali (con Edge o Chrome, già presenti in Windows) e lancia Inno Setup.
Il risultato è `installer\uscita\EssenzaBase-Setup-<versione>.exe`. La versione è quella di `project()` in `CMakeLists.txt`.

## Com'è fatta

```
src/
  Main.cpp              avvio: motore, registro dei comandi, server MCP, finestra
  Sessione.*            il progetto aperto (Edit del motore), cartelle in Documenti
  Finestra.*            finestra principale: trasporto, schede, stato
  comandi/              TUTTE le funzioni, una per comando (Registro, ComandiBase, ComandiPlugin, ...)
  ui/                   timeline (VistaTracce), pannelli Mixer/Note/Plugin/Tastiera, finestra Tracce
  midi/MappeMidi.*      tastiere e superfici MIDI, mappe controllo → comando
  mcp/ServerMcp.*       il server MCP (Streamable HTTP su 127.0.0.1:7777)
  ponte/Ponte.cpp       essenza-mcp.exe, il ponte stdio per Claude Desktop
  plugin/               scansione dei VST3 e finestre dei plugin
plugins/                gli nove plugin Essenza (JUCE, VST3) e le parti comuni
mappe/, modelli/        esempi copiati in Documenti\Essenza al primo avvio
ai/                     configurazione di Claude Desktop e skill
installer/              script di Inno Setup
docs/                   i manuali
libs/                   librerie di terzi: non modificarle
```

### La regola principale: tutto è un comando

Ogni funzione è un **comando** registrato nel `Registro` (`src/comandi/`): un nome, una descrizione in italiano
(che l'AI legge per capire quando usarlo), lo schema dei parametri e una funzione che restituisce JSON.
L'interfaccia, il server MCP e le mappe MIDI chiamano **solo** comandi. Un comando nuovo è quindi subito:

- uno strumento MCP per l'AI, con la sua descrizione;
- un passo di annulla;
- richiamabile da un controller MIDI, se ha il flag `midi`.

Un esempio minimo, da aggiungere in una delle funzioni `registraComandi...`:

```cpp
r.aggiungi ({
    "tempo_raddoppia",
    "Raddoppia il tempo del progetto (per esempio da 60 a 120 bpm).",
    schema ({}),
    false,                       // non chiamabile da MIDI
    [&s] (const json&)
    {
        auto* tempo = s.edit().tempoSequence.getTempo (0);
        auto nuovo = tempo->getBpm() * 2.0;
        if (nuovo > 400.0)
            throw ErroreComando ("oltre 400 bpm non si va");
        tempo->setBpm (nuovo);
        return json { { "bpm", nuovo } };
    }
});
```

Gli errori d'uso si segnalano con `throw ErroreComando ("messaggio chiaro")`: l'interfaccia li mostra nella riga di
stato, l'AI li riceve come errore e di solito si corregge da sola.

### Le altre regole

- I comandi girano sul thread dei messaggi (il server MCP li inoltra lì): l'Edit del motore non è thread-safe.
- Tracce indicate con il numero (da 1) o il nome, tempi in secondi, percorsi assoluti.
- Nomi e commenti in italiano. I testi non ASCII dell'interfaccia con `"..."_u`; i sorgenti sono UTF-8 (`/utf-8`).
- Le librerie in `libs/` non si modificano.

`CLAUDE.md` ha tutti i dettagli, comportamento per comportamento.

## Provare senza mani

Ciò che si fa col mouse si prova a mano. Il resto si prova parlando al server MCP, anche da PowerShell:

```powershell
$corpo = '{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"stato","arguments":{}}}'
Invoke-RestMethod -Uri http://127.0.0.1:7777/mcp -Method Post -Body $corpo -ContentType 'application/json'
```

Per sapere se una traccia suona, il comando `livelli`; per il volume di un mix, `analizza`.

## Licenza

Essenza Base è AGPL v3, come JUCE (AGPL v3 o licenza commerciale) e Tracktion Engine (GPL v3 o commerciale).
Se distribuisci una versione modificata, anche solo agli amici, devi dare anche il suo sorgente con la stessa licenza.
