# Essenza Base

Una DAW per Windows, piccola e senza fronzoli: registri, metti gli effetti, mixi ed esporti.
Si può usare da sola, col mouse, oppure **dialogando con un'intelligenza artificiale** (Claude Desktop)
che la comanda al posto tuo: «crea un progetto dagli stem di Suno», «metti un compressore sulla voce»,
«controlla che il brano non distorca».

Nasce da Essenza, la DAW personale di Fabio, ed è la sua versione da condividere.

## Cosa c'è dentro

- **Tracce audio e MIDI**: registrazione, loop, metronomo, pre-roll, annulla e ripeti.
- **Mixer** con volume, pan, mute, solo, bus ed effetti in mandata.
- **Nove plugin Essenza** (VST3), usabili anche in altre DAW:
  EQ, Compressore, Limiter, Riverbero, Spettro, Synth, Batteria, Campionatore, Monitor MIDI.
- **Tastiera a schermo** per suonare qualche nota anche senza una tastiera MIDI.
- **Plugin VST3 di terzi**: quelli che hai già installato.
- **Esportazione** in WAV, FLAC e MP3, con misura del volume (loudness) per lo streaming.
- **Server MCP**: l'interfaccia con cui un'AI comanda Essenza. Ogni funzione della DAW è un comando.

## Cosa serve

- Windows 10 o 11 a 64 bit.
- Una scheda audio qualsiasi: va bene anche quella integrata nel PC.
  Una scheda esterna con driver ASIO dà meno ritardo quando si suona dal vivo.
- Facoltativi: una tastiera MIDI, un account gratuito di Claude (per comandarla dialogando).

## Da dove cominciare

| Guida | Per chi |
|---|---|
| [Installazione](docs/installazione.md) | Tutti: installare, primo avvio, scheda audio |
| [Manuale d'uso](docs/uso.md) | Tutti: la finestra, le tracce, registrare, mixare, esportare |
| [Essenza con Claude Desktop](docs/claude-desktop.md) | Chi vuole comandarla dialogando |
| [Esempi di prompt](docs/esempi-prompt.md) | Frasi pronte da copiare |
| [Essenza e Suno](docs/suno.md) | Dagli stem di Suno a un mix pulito, passo per passo |

I manuali ci sono anche in PDF, nella cartella [`docs/pdf`](docs/pdf).

## Altre AI

Essenza parla il protocollo **MCP** (Model Context Protocol) all'indirizzo `http://127.0.0.1:7777/mcp`,
e con il ponte `essenza-mcp.exe` anche come programma da lanciare. Qualsiasi AI che supporti MCP può
comandarla, ma ogni servizio ha regole diverse a seconda del piano (gratuito o a pagamento) e cambiano
spesso: le istruzioni le trovi nella documentazione della tua AI. Le guide qui descrivono Claude Desktop,
che funziona con l'account gratuito. E Essenza funziona benissimo anche senza nessuna AI.

## Compilare dal sorgente

Per chi vuole modificarla: [docs/sviluppo.md](docs/sviluppo.md).

## Licenza

Essenza Base è software libero, distribuito con la licenza **GNU AGPL v3** (vedi [LICENSE](LICENSE)),
come richiedono le librerie su cui è costruita: [JUCE](https://juce.com) e
[Tracktion Engine](https://github.com/Tracktion/tracktion_engine). ASIO è un marchio di Steinberg Media Technologies GmbH.
