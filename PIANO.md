> Questo è il piano originale di Essenza, la DAW personale da cui nasce Essenza Base: resta qui per i principi
> e per la storia delle scelte. Le date e i nomi sono quelli dello sviluppo originale.

# Essenza — piano di lavoro

> **Meno c'è, meno si rompe.**

Una DAW personale, essenziale, per Windows. Registra, suona i VST3, importa tracce audio, mixa ed esporta.
Fin dal primo giorno si può comandare da Claude tramite un server MCP integrato, e dalle superfici MIDI
(pedaliera compresa) tramite le stesse funzioni.

> **Chiuso il 12/11/2026, dopo il collaudo dei passi 10 e 11.** Le funzioni sono complete: non si aggiunge altro.
> - Archivio (passo 7) e video (passo 8) restano **fuori** da Essenza: sono progetti a sé, che lavorano sui file esportati.
>   Il metronomo condiviso (passo 9) passa tra le cose «solo se servirà».
> - Fine settimana del 14-15/11: verifiche nell'uso vero. I bug che vengono fuori si correggono in una **sessione di debug a parte**,
>   un bug alla volta, senza aggiungere funzioni.
> - Eccezione chiesta da Fabio il 14/11: il **loop a mano** (pulsante Loop e tasto L, zona trascinata sul righello, `trasporto` con
>   `loop` "brano", "alterna", "togli_zona"), in ascolto e in registrazione.
> - Poi: preparare il repository perché gli amici si facciano la loro DAW partendo da qui con le loro IA (niente exe pronti,
>   solo il sorgente e le istruzioni per costruire). Le decisioni si prendono insieme prima di cominciare.

---

## Principi

1. **Un'azione, un comando.** Ogni operazione (creare una traccia, caricare un plugin, spostare una clip) è un
   *comando* con un nome, parametri chiari e una risposta in JSON. L'interfaccia, il server MCP e la mappa MIDI
   chiamano gli stessi comandi: non esiste niente che un pulsante può fare e Claude o la pedaliera no.
2. **Prima l'MCP, poi la grafica.** Il nucleo dei comandi e il server MCP si scrivono prima dell'interfaccia.
   Si verifica tutto parlando con Claude, poi si disegna solo quello che serve davvero a mano.
3. **Lo stato si legge sempre.** Un comando restituisce in qualsiasi momento il quadro completo del progetto:
   tracce, clip, plugin, parametri, tempo, posizione. Claude non deve mai indovinare.
4. **Il nucleo resta piccolo.** Le integrazioni (Suno, video, archivio, metronomo) sono moduli separati che
   aggiungono comandi al registro. Se un modulo si rompe o si toglie, la DAW continua a suonare.
5. **Niente che non usiamo.** Ogni funzione nuova deve rispondere alla domanda: «la userò questa settimana?»
6. **Aspetto zen.** Una finestra, fondo scuro, un solo colore d'accento, tipografia curata, nessuna icona superflua.

## Non faremo (almeno per ora)

Browser di campioni, negozio, IA integrata, temi, notazione, VST2, plugin a 32 bit, supporto Mac/Linux.

---

## Fondamenta tecniche

| Pezzo | Scelta | Perché |
|---|---|---|
| Motore audio | [Tracktion Engine](https://github.com/Tracktion/tracktion_engine) v3.2 (sottomodulo git) | È il motore di Waveform: registrazione, playback, VST3, automazione, render, Ableton Link già pronti |
| Framework | JUCE (incluso nel motore) | Finestre, ASIO/WASAPI, MIDI, hosting VST3 |
| Driver audio | ASIO (SDK Steinberg, ora con licenza GPLv3) + WASAPI di riserva | Bassa latenza con la Scarlett 4i4 |
| Server MCP | HTTP locale su `127.0.0.1` ([cpp-httplib](https://github.com/yhirose/cpp-httplib) + [nlohmann/json](https://github.com/nlohmann/json), un header ciascuno) | Claude Code si collega con una riga, nessun processo esterno |
| Compilazione | CMake + Ninja + MSVC (Build Tools 2022) | Una riga per compilare, niente IDE obbligatorio |
| Formato progetto | Edit XML di Tracktion (`.essenza`) | Leggibile, versionabile con git |

Solo VST3 a 64 bit: i plugin VST2 non si caricano.

Licenza: AGPLv3, come JUCE (vedi `LICENSE`).

---

## Passi

### 0 — Fondamenta  *(1 sessione)*
- Aggiungere Tracktion Engine come sottomodulo, scaricare l'SDK ASIO.
- `CMakeLists.txt` minimo: una finestra vuota che si apre e chiude.
- Scelta del dispositivo audio (ASIO Focusrite) e MIDI, salvata in un file di impostazioni.
- ✅ **Fatto quando:** `build.ps1` compila e la finestra suona un tono di prova sulla Scarlett.

### 1 — Nucleo comandi + server MCP  *(priorità assoluta, 1–2 sessioni)*
- Registro dei comandi: nome, descrizione, schema dei parametri, funzione, e un flag *«ha senso via MIDI»*.
  Lo stesso registro produce l'elenco degli strumenti MCP: aggiungere un comando significa renderlo subito
  disponibile a Claude (e, se ha senso, alla mappa MIDI).
- Server MCP (Streamable HTTP) su `http://127.0.0.1:7777/mcp`, attivo solo in locale.
- Primi comandi:
  - `stato` — fotografia completa del progetto in JSON
  - `progetto_nuovo`, `progetto_apri`, `progetto_salva`
  - `traccia_aggiungi`, `traccia_rimuovi`, `traccia_rinomina`
  - `trasporto` (play, stop, posizione, loop), `tempo_imposta` (bpm, metro)
  - `audio_importa` (WAV/AIFF/FLAC/MP3 su una traccia, a una posizione)
- Collegamento a Claude Code:
  ```bash
  claude mcp add --transport http essenza http://127.0.0.1:7777/mcp
  ```
- ✅ **Fatto quando:** da Claude creo un progetto, aggiungo tre tracce, importo un file audio e lo sento suonare,
  senza toccare il mouse.

### 2 — Plugin  *(1–2 sessioni)*
- Scansione dei VST3 in un processo separato (un plugin difettoso non fa cadere la DAW), con cache su disco.
- Comandi: `plugin_scansiona`, `plugin_scansione_stato`, `plugin_elenca` (filtro per nome/produttore/tipo),
  `plugin_inserisci`, `plugin_rimuovi`, `plugin_parametri` (lettura), `plugin_imposta` (scrittura e bypass),
  `plugin_preset` (programmi e file .vstpreset), `plugin_finestra`.
- Elenco **preferiti** (`plugin_preferito`): i plugin che usi davvero compaiono per primi, gli altri restano nascosti.
- ✅ **Fatto quando:** Claude carica Analog Lab V su una traccia e cambia un parametro che vedo muoversi.

### 3 — MIDI e superfici di controllo  *(2 sessioni)*
- Ingresso MIDI dalle tastiere (Roland FP-10, Oxygen Pro Mini, Rock Jam 25) verso la traccia selezionata.
- Comandi: `traccia_seleziona`, `midi_clip_crea`, `midi_note_scrivi`, `midi_note_leggi`, `midi_quantizza`,
  `midi_dispositivi`; anticipati dal passo 6 perché servono alle superfici: `mix_imposta`, `livelli`.
- **Mappa MIDI → comandi** in un file JSON leggibile (`mappe/*.json`), un file per dispositivo:
  ogni messaggio (nota, CC, program change) chiama un comando del registro con i suoi parametri.
  - Comandi per gestirla: `mappa_elenca`, `mappa_imposta`, `mappa_impara` (premi il pedale, Essenza lo associa).
  - Mappe iniziali: **APC mini mk2** (mute/solo/selezione per traccia, fader = volume, trasporto), **PedaleMIDI**
    (porta loopMIDI, per ora solo trasporto), **Oxygen Pro Mini** (tastiera; i controlli si associano con
    `mappa_impara`). Sull'APC anche arm per traccia (note 24-31), registra (114), metronomo (115), pre-roll (116); punch, marker e undo quando serviranno.
- **Ritorno di stato** (MIDI out): LED dell'APC mini e NeoPixel della pedaliera mostrano play, registrazione,
  arm, mute. Il protocollo dei LED della pedaliera si concorda nel progetto PedaleMIDI.
- Ingresso BLE della pedaliera: oggi via MIDIberry + loopMIDI; da verificare se Windows MIDI Services lo
  gestisce direttamente, così si toglie un anello della catena.
- ✅ **Fatto quando:** avvio e fermo il trasporto da una superficie e il suo LED si accende. La pedaliera seguirà
  quando esisterà fisicamente; la registrazione col piede si verifica al passo 5.

### 4 — Interfaccia zen  *(2 sessioni)*
- Una sola finestra: barra di trasporto in alto, tracce in verticale, timeline orizzontale, sotto un pannello a
  schede **Mixer / Note / Plugin** (la scheda Archivio arriverà col passo 7).
- Clip audio con forma d'onda, clip MIDI con note in miniatura; spostare, tagliare, ridimensionare.
- Comandi: `clip_sposta`, `clip_ridimensiona`, `clip_taglia`, `clip_rimuovi`, `annulla`, `ripeti`.
- Una traccia è audio o MIDI secondo quello che contiene; se è vuota accetta tutto.
- **Master**: volume generale, misuratore e catena di plugin (per esempio EQ e limiter, facoltativi); nei comandi è
  `"master"` al posto della traccia. I bus di mandata restano al passo 6: lavorano in parallelo, non su tutto il mix.
- Tastiera prima del mouse: spazio, ↑/↓, Ctrl+S, Ctrl+Z, Ctrl+Y, Canc, T, M, S (R arriva col passo 5).
- Palette: fondo quasi nero, testo grigio caldo, un accento ambra.
- ✅ **Fatto quando:** posso fare a mano il lavoro di tutti i giorni su tracce, clip, note, plugin e mix, senza
  leggere un manuale. Restano solo a Claude: parametri e preset dei plugin, mappe MIDI.

### 5 — Registrazione  *(1 sessione)*
- Arm della traccia, registrazione audio e MIDI, metronomo interno, pre-roll.
- Comandi: `ingressi`, `ingresso_stereo`, `traccia_ingresso`, `traccia_arm`, `registra_base`, `registra`, `metronomo`, `preroll`. Anticipato dal passo 6 per poter ascoltare il risultato: `esporta`
  (solo WAV, con o senza plugin e volumi).
- Il metronomo si comanda da interfaccia, MCP e superfici. Niente tap tempo, per scelta. L'app Android del metronomo sarà un plugin esterno.
- MIDI Clock verso le superfici: `midi_clock` e pulsante Sync, porta per porta. Non sulla porta dei LED, e senza Start e Stop se il pre-roll parte da prima di 0 (limite del motore, vedi `CLAUDE.md`).
- ✅ **Fatto quando:** registro chitarra o voce con latenza bassa e la clip compare al posto giusto.

### 6 — Mix ed esportazione  *(1 sessione)*
- Volume, pan, mute, solo, invii a un bus effetti; automazione di volume e parametri.
- Comandi: `mix_imposta`, `bus_crea`, `invio_imposta`, `automazione_scrivi`, `esporta` (WAV/FLAC/MP3).
- Comando `analizza` per Claude: picchi, loudness (LUFS), clipping per traccia.
- Realizzati in più: `automazione_leggi`, `automazione_cancella`. Bus, invii e automazione stanno nei comandi, senza grafica: si aggiunge solo se manca.
- ✅ **Fatto quando:** esporto un brano finito e Claude mi dice se è troppo forte.

### 7 — Materiale Suno  *(l'archivio dei brani è rimasto fuori da Essenza, deciso il 12/11/2026)*
- `progetto_da_cartella` crea il progetto dagli stem di una cartella, audio e MIDI.
- `progetto_da_modello` crea una sessione da un modello in `modelli/` (in Essenza Base lo `standard`: Voce, Chitarra, Synth, Batteria).

### 8 — Video  *(fuori da Essenza, deciso il 12/11/2026)*
- `esporta` dà il WAV, il video lo fa un programma a parte. Niente plugin video: un VST vede l'audio a blocchi e non il testo.

### 9 — Metronomo condiviso con Gufo MusiLab  *(rimandato il 12/11/2026: solo se servirà)*
- **Ableton Link** su Wi-Fi: DAW e telefono condividono tempo, battuta e avvio, senza cavi né configurazioni.
  Tracktion Engine supporta già Link; nell'app Android va aggiunto tramite NDK (la libreria Link è C++).
- Comandi: `link_attiva`, `link_stato` (quanti dispositivi collegati, tempo condiviso).
- Il Gufo diventa il metronomo visivo/sonoro in cuffia del musicista lontano dal PC.
- ✅ **Fatto quando:** cambio tempo in Essenza e il Gufo sul telefono lo segue a tempo.

### 10 — Il kit di plugin di Essenza  *(una sessione per plugin; specifiche da decidere con Fabio)*
Plugin VST3 nostri in `plugins/`, nello stile di Essenza e con il gufo, per lavorare sugli stem di Suno anche senza plugin esterni.
- ✅ **Essenza Spettro**: analizzatore a 16 bande, quattro modi, schemi colori, due VU a lancetta, preset.
- ✅ **Essenza EQ**: sei bande (la prima e l'ultima anche taglio o scaffale), guadagno in ingresso e in uscita, curva con i punti da
  trascinare, preset. Le parti comuni (stile, preset) sono in `plugins/comune`.
- ✅ **Essenza Riverbero**: dimensione, smorzamento, larghezza, pre-ritardo, tagli sul riverbero e mix; disegno della coda; preset
  per voce, pianoforte, stanza, sala, scuro e da bus.
- ✅ **Essenza Compressore**: soglia, rapporto, ginocchio, attacco, rilascio, guadagno, mix; curva di trasferimento e storia della riduzione.
- ✅ **Essenza Limiter**: ingresso, tetto, rilascio, anticipo di 1,5 ms; storia della riduzione, picco in uscita e riduzione massima.
- ✅ **Essenza Synth**: lo strumento MIDI del kit, sottrattivo e otto voci. Due oscillatori con unisono, sub e rumore, filtro a
  quattro forme con saturazione, due inviluppi, LFO anche a tempo, mono e legato con glide, chorus; oscilloscopio; nove preset.
  Il synth «tosto» sarà un progetto a parte: qui resta l'essenziale.
- ✅ **Essenza Batteria**: otto pezzi sintetizzati sulle note General MIDI, livello, accordatura e lunghezza per pezzo, grinta, pad
  che si accendono e si cliccano; cinque kit (Analogica, Corta, Profonda, Leggera, Grintosa). Per provare il MIDI e accompagnare lo studio.
- ✅ **Essenza Monitor MIDI** (eccezione alla chiusura, chiesta da Fabio il 14/11/2026): mostra in un terminale ciò che passa sul
  MIDI della traccia, senza toccarlo; filtri di cattura, pausa, contatori, log salvato in testo, CSV o JSON. Claude lo legge con
  `midi_log` (riassunto e ultimi messaggi), dal file che il plugin tiene aggiornato.
- ✅ `plugin_imposta` accetta il valore anche come testo nelle unità del plugin («1,2 kHz», «30 ms», «Sega»): Claude imposta un suono a parole.
- Da fare con Fabio: ritoccare i preset di fabbrica dopo l'ascolto (il riverbero e il synth per primi).
- ✅ **Fatto quando:** uno stem di Suno si pulisce, si comprime, si mette in uno spazio e si porta a volume solo con il kit.

### 11 — Dalla canzone Suno al progetto  *(✅ collaudato il 12/11/2026; il flusso completo resta nella skill `essenza`)*
«Crea il progetto per la canzone <titolo>» → Claude, con il server MCP di Suno e quello di Essenza:
1. `library-search` sul titolo (più versioni con lo stesso titolo: si sceglie quella indicata, per esempio con il «#»).
2. `audio-stems-create` in modo `twelve` (50 crediti; `two` ne costa 10), poi `audio-stems-retrieve` finché non è `complete` (circa 2 minuti).
3. `audio-download` in WAV della prima versione di ogni parte: **un credito di download per file**, va chiesto a Fabio. Massimo
   circa 5 richieste di fila, poi Suno risponde `rate_limited`. I link scadono dopo un'ora.
4. File in `Documenti\Essenza\Stem\<titolo>\<titolo> (VOCALS).wav` ecc., poi `progetto_da_cartella` e `tempo_imposta` con il BPM scritto nello stile.
Deciso il 12/11:
- Ordine, nomi e colori non seguono uno schema: si fanno nella **finestra Tracce** (pulsante «Tracce» sotto i nomi delle tracce, o
  `tracce_finestra`), oppure a parole con `traccia_sposta`, `traccia_rinomina`, `traccia_colore`. ✅
- Il **riempimento** (`tracce_riempimento`): % del brano in cui la traccia suona (audio sopra -50 dBFS, note MIDI di almeno 0,3 s).
  Le parti quasi vuote si spuntano nella finestra o si tolgono con `tracce_elimina_vuote` (prima l'elenco, poi `conferma`). ✅
- Plugin già inseriti: solo **Essenza Limiter sul master** (preset Sicurezza); il resto dipende dal brano. ✅
Non fatti, per la chiusura: MIDI degli stem (`audio-midi`, gratis sugli stem) e un comando unico; i passi sopra li fa Claude in dialogo.

### Poi, solo se servirà
Ableton Link con il Gufo (passo 9), marker, tracce di accordi, preset di traccia, CLAP.

---

## Come lavoreremo

- Una sessione = un passo, con un commit a fine passo.
- Ogni comando nuovo nasce insieme alla sua descrizione MCP, alla decisione «MIDI sì/no» e a un breve test.
- Dopo ogni passo provi tu la DAW e decidiamo cosa togliere prima di aggiungere.
