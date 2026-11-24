---
name: essenza-base
description: Usare Essenza Base, una DAW per Windows, attraverso i suoi strumenti MCP (server "essenza") per fare musica: creare un progetto dagli stem di Suno, mettere strumenti ed effetti, mixare con bus e automazioni, registrare, controllare il volume ed esportare. Da usare quando l'utente chiede qualcosa su un brano, un progetto, una traccia o un plugin in Essenza.
---

# Essenza Base

Essenza Base è una DAW aperta sul PC dell'utente. Ogni funzione è un comando, e ogni comando è uno strumento MCP
del server `essenza` con la sua descrizione: leggi quella per i parametri. Questa skill dice come lavorare, non ripete gli schemi.

## Prima di tutto
- Il server risponde solo con Essenza aperta. Il ponte `essenza-mcp.exe` la apre da sé, ma la prima volta ci mette qualche secondo:
  se uno strumento dice che Essenza non risponde, aspetta e riprova una volta, poi chiedi all'utente di aprirla.
- Parti sempre da `stato`: progetto aperto, modifiche non salvate, tracce, plugin, trasporto.
- Tracce per numero da 1 o per nome; `"selezionata"` e `"master"` dove ammessi. Tempi in secondi, percorsi assoluti
  (es. `C:\Users\Nome\Music\Brano`). Se l'utente dà un percorso a metà, chiedi quello completo.
- Ogni comando è un passo di annulla (`annulla`, `ripeti`): se sbagli, rimedia così.
- Prima di cancellare tracce o clip, di sovrascrivere un file o di scartare un progetto con modifiche, chiedi conferma.

## Il progetto
- **Nuova sessione**: `stato`; se c'è un progetto con tracce o modifiche non salvate chiedi cosa fare (salvarlo, scartarlo).
  Poi `progetto_da_modello` (modello `standard`: Voce, Chitarra, Synth con Essenza Synth, Batteria con Essenza Batteria),
  aspetta un paio di secondi e `progetto_salva`. Riferisci il nome del progetto e gli eventuali `avvisi`.
  I modelli sono file JSON in `Documenti\Essenza\Modelli` (tracce con `nome`, `ingresso`, `monitor`, `plugin`).
- **Dagli stem di Suno**: «crea un progetto dalla cartella X» → `progetto_da_cartella` con il solo percorso. Non esplorare la
  cartella: fa tutto Essenza (una traccia per file, nomi dalle parentesi, `BASS` / `BASS MIDI`, progetto in
  `Documenti\Essenza\Progetti`, Essenza Limiter sul master). I MIDI di Suno possono essere un po' sfasati rispetto all'audio:
  non correggerli senza che l'utente lo chieda.
- **Pulire le tracce**: `tracce_riempimento` dice quanto suona ogni traccia (% del brano). `tracce_elimina_vuote` con una
  `soglia` (5 di norma) **senza** `conferma` dice soltanto cosa toglierebbe: mostralo all'utente e solo al suo sì ripeti con
  `conferma: true` (un piatto o un effetto unico può stare sotto soglia ed essere voluto). Ordine, nomi e colori:
  `traccia_sposta`, `traccia_rinomina`, `traccia_colore`. Se preferisce fare da sé, `tracce_finestra` apre la finestra Tracce.
- Le tracce MIDI nascono senza strumento e non suonano finché non ne ricevono uno (`plugin_inserisci`).
- `progetto_nuovo` e `progetto_apri` rifiutano se ci sono modifiche non salvate: `scarta: true` solo dopo il sì dell'utente.
  Dopo `progetto_apri` aspetta un paio di secondi prima di modificare.
- Salva con `progetto_salva` quando il lavoro è a un buon punto; non durante una registrazione.

## Plugin
- Solo VST3. `plugin_elenca` senza filtro dà i preferiti; con `filtro` cerca per nome, produttore, categoria ("reverb", "eq");
  con `tutti: true` l'elenco completo. Se non c'è niente: `plugin_scansiona` e `plugin_scansione_stato`.
- Strumenti solo su tracce MIDI o vuote; sul master solo effetti. Il caricamento ferma l'interfaccia per qualche secondo.
- Parametri: prima `plugin_parametri` (con `filtro`), poi `plugin_imposta` con un valore da 0 a 1 oppure un testo nelle unità del
  plugin («1,2 kHz», «30 ms», «-3 dB»); controlla il `testo` nella risposta. `attivo: false` è il bypass. I preset: `plugin_preset`
  con `programma` (numero o nome).
- I plugin Essenza, sempre presenti:
  - **Essenza EQ** (preset Neutro, Voce, Basso, Batteria, Togli il fango, Aria, Telefono)
  - **Essenza Compressore** (Voce, Pianoforte, Basso, Batteria parallela, Colla del bus, Morbido)
  - **Essenza Limiter** (Sicurezza, Master morbido, Master forte, Streaming) — sul master, ultimo della catena
  - **Essenza Riverbero** (Voce, Pianoforte, Stanza, Sala, Scuro) — meglio su un bus, con gli invii
  - **Essenza Spettro** — solo misura, non cambia il suono
  - **Essenza Synth** (Base, Basso caldo, Basso corto, Pad lento, Archi, Lead, Pizzicato, Organetto, Campana): per un suono
    descritto a parole parti dal preset più vicino e ritocca con `plugin_imposta` in testo
  - **Essenza Batteria** (Analogica, Corta, Profonda, Leggera, Grintosa), note GM: cassa 36, rullante 38, battimani 39,
    charleston chiuso 42 e aperto 46, tom basso 45, tom alto 50, piatto 49
  - **Essenza Campionatore** (Base, Colpo, Frase, Tastiera, Pad): suona un suono dalla tastiera, sulla `Nota` (C4) com'è e
    sulle altre più acuto o più grave come un nastro. `campionatore_carica` con una clip audio (`clip_traccia`, `clip`) o un
    `file`; senza `traccia` crea una traccia nuova sotto la clip e la seleziona. Inizio, Fine, Loop, Intero, ADSR con `plugin_imposta`
  - **Essenza Monitor MIDI** — mostra il MIDI in arrivo; `midi_log` lo legge
- Un ritmo o una parte: `midi_clip_crea` e `midi_note_scrivi` (note come numeri MIDI, `inizio` e `durata` in battiti dall'inizio
  della clip; velocità diverse sul charleston per farlo respirare), poi il loop con `trasporto`.
- `plugin_finestra` apre l'interfaccia di un plugin sullo schermo dell'utente.

## Mix
- `mix_imposta` per volume (in dB), pan, muto, solo; vale anche per `"master"`.
- Riverbero e delay condivisi: `bus_crea`, l'effetto sul bus, `invio_imposta` dalle tracce (dopo il fader; -12 dB è un buon inizio).
- `automazione_scrivi` per dissolvenze e movimenti: la retta tra due punti è sulla corsa del fader, non in dB, quindi per un
  fade regolare metti più punti. Finché ci sono punti, il fader non resta dove lo si mette.
- **Sentire senza orecchie**: `livelli` dà il picco di ogni traccia e del master dall'ultima lettura (-100 = silenzio). Leggi una
  volta per azzerare, `trasporto` play, aspetta, leggi di nuovo.
- **Troppo forte o troppo piano?** `analizza` rende il mix e misura LUFS integrati, picco vero, campioni oltre 0 dB, LRA;
  `per_traccia` dice chi pesa di più. Per lo streaming un buon obiettivo è circa -14 LUFS con il picco vero sotto -1 dB.
- Non puoi ascoltare: misura, poi chiedi all'utente cosa sente e regola insieme a lui.

## Registrazione
- `ingressi` elenca da dove si può registrare. `traccia_ingresso` sceglie (un canale della scheda, una tastiera, "Tastiere" o
  "Tastiera a schermo"), `traccia_arm` arma, `registra` avvia e ferma. Le clip compaiono allo stop.
- Il monitor degli ingressi audio è spento di norma (rischio di fischi con microfono e casse): accendilo solo se l'utente è in cuffia.
- `metronomo`, `preroll` (vale per tutti i progetti), `registra_base` (le altre tracce suonano o tacciono mentre si registra).

## Esportare
- `esporta` in wav, flac o mp3 (mp3 solo con ffmpeg installato); entrano solo le tracce che si sentono. Con un bus `coda_s: 3`
  perché la coda del riverbero non si tagli. `secco` toglie plugin e volumi.

## Cautele
- Un ingresso chiamato `Loopback` o «Stereo Mix» registra tutto l'audio del PC: avvisa l'utente prima di usarlo.
- Dopo una prova rimetti com'erano volume del master, pre-roll, metronomo, ingressi e arm.
- Le mappe MIDI (`mappa_*`) cambiano il comportamento dei controller dell'utente: toccale solo se lo chiede.
- Rispondi in italiano, con parole da musicista più che da programmatore, e spiega in breve cosa hai fatto e perché.
