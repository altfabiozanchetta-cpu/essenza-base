# Esempi di prompt

Frasi pronte da scrivere a Claude Desktop con Essenza aperta. Sono esempi, non formule magiche: Claude
capisce anche se le dici con parole tue. Dove c'è un percorso, metti il tuo (vedi il trucco
**Copia come percorso** in [Essenza con Claude Desktop](claude-desktop.md#5-lavorare-bene-con-claude)).

Accanto a ogni esempio c'è, in breve, cosa fa Claude dietro le quinte: serve a capire cosa aspettarsi,
non a scriverlo tu.

## Per cominciare

> Che progetto è aperto in Essenza? Dimmi tracce e plugin.

*`stato`: nome del progetto, tracce, clip, plugin, tempo.*

> Apri una nuova sessione con il modello standard.

*`progetto_da_modello`: quattro tracce (Voce, Chitarra, Synth con Essenza Synth, Batteria con Essenza
Batteria), progetto salvato in Documenti\Essenza\Progetti con la data nel nome.*

> Cerca i plugin installati e dimmi quali effetti ho.

*`plugin_scansiona`, poi `plugin_elenca` con il tipo effetto.*

> Salva il progetto.

## Gli stem di Suno

> Crea un progetto dalla cartella C:\Users\Nome\Music\Suno\Il mio brano Stems

*`progetto_da_cartella`: una traccia per stem, tempo preso dai MIDI, Limiter sul master. Vedi [Essenza e Suno](suno.md).*

> Quali tracce suonano poco? Proponimi quali togliere, ma non toglierle ancora.

*`tracce_riempimento` e `tracce_elimina_vuote` senza conferma: ti mostra l'elenco e aspetta il tuo sì.*

> Va bene, togli quelle sotto il 5 %, tranne le percussioni.

> Metti in ordine le tracce: batteria, basso, chitarre, tastiere, voci. Colora la batteria di rosso,
> il basso di arancio, le voci di azzurro.

*`traccia_sposta` e `traccia_colore`.*

> Aprimi la finestra Tracce, faccio io.

## Effetti e suono

> Metti Essenza EQ sulla voce con il preset Voce e aprimi la finestra del plugin.

*`plugin_inserisci`, `plugin_preset`, `plugin_finestra`.*

> Il basso rimbomba: togli un po' di 200-300 Hz con l'EQ.

*Un EQ sul basso con una campana a circa 250 Hz, -3 dB. Ti dice cosa ha messo: ascolta e rispondi.*

> Ora è troppo magro, rimetti metà di quello che hai tolto.

> Comprimi la voce in modo naturale, senza schiacciarla.

*Essenza Compressore, preset Voce, eventualmente ritoccato.*

> Crea un bus riverbero con Essenza Riverbero preset Sala e mandaci voce e chitarre, la voce un po' più delle chitarre.

*`bus_crea`, `plugin_inserisci` sul bus, `invio_imposta` dalle tracce.*

> Togli il riverbero dalla batteria, è troppo lontana.

> Spegni per un momento tutti gli effetti della voce, voglio sentire la differenza. Poi riaccendili.

*`plugin_imposta` con `attivo: false` e poi `true`.*

## Volume e mix

> Abbassa la batteria di 2 dB e porta le chitarre un po' a sinistra e un po' a destra.

*`mix_imposta` con volume e pan.*

> Metti in solo voce e basso.

> Il brano è troppo forte o troppo piano per Spotify?

*`analizza`: loudness in LUFS, picco vero, campioni tagliati, e cosa conviene fare.*

> Quale traccia pesa di più nel mix?

*`analizza` con `per_traccia`.*

> Porta il mix intorno a -14 LUFS senza far distorcere niente.

*Regola il Limiter sul master (preset Streaming o Master morbido), poi rimisura.*

> Fai una dissolvenza finale sugli ultimi 10 secondi.

*`automazione_scrivi` sul volume del master o delle tracce, con più punti per una discesa regolare.*

## MIDI e strumenti

> Sulla traccia Synth metti il preset Pad lento e rendilo più scuro.

*`plugin_preset`, poi `plugin_imposta` sul taglio del filtro.*

> Scrivi un giro di batteria rock di due battute a 100 bpm sulla traccia Batteria e mettilo in loop.

*`tempo_imposta`, `midi_clip_crea`, `midi_note_scrivi` con cassa, rullante e charleston, poi il loop.*

> Fai il charleston più umano, con velocità diverse.

> Scrivi una linea di basso in La minore che segua la batteria, sulla traccia Basso con Essenza Synth preset Basso caldo.

> Prendi la clip della voce sulla traccia 3 e mettila in un campionatore, così la suono dalla tastiera.

*`campionatore_carica` con la clip: crea una traccia nuova con Essenza Campionatore e la seleziona.*

> Nel campionatore fai partire il suono da metà e mettilo in loop, con un attacco lento.

*`plugin_imposta` su Inizio, Loop e Attacco (anche in testo: "50 %", "800 ms").*

> Metti nel campionatore il file C:\Suoni\campana.wav sulla traccia 5 e fallo suonare sul La3.

*`campionatore_carica` con `file`, poi `plugin_imposta` sul parametro Nota con "A3".*

> Quantizza la clip che ho appena registrato ai sedicesimi.

*`midi_quantizza`.*

> Cosa arriva dalla mia tastiera? Non sento niente.

*Mette Essenza Monitor MIDI sulla traccia e legge il log con `midi_log`: vede se arrivano note, su che canale, con che velocità.*

## Registrare

> Prepara una traccia per registrare la chitarra dall'ingresso 2, con il metronomo e una battuta di pre-roll.

*`traccia_aggiungi`, `traccia_ingresso`, `traccia_arm`, `metronomo`, `preroll`.*

> Fai un loop dalla battuta 9 alla 17 e registra la voce lì finché non ti dico basta.

*`trasporto` con la zona di loop, `registra`.*

> Registra la tastiera sulla traccia Synth, senza sentire le altre tracce.

*`registra_base` spento, `traccia_arm`, `registra`.*

## Esportare

> Esporta il mix in WAV nella cartella Musica.

> Esporta un MP3 da mandare agli amici, con 3 secondi di coda per il riverbero.

> Esporta solo la voce, senza effetti, per mandarla a chi fa il mix.

*Solo sulla voce e `esporta` con `secco`.*

## Lavori interi

> Ho appena creato il progetto dagli stem. Fai un primo mix di base: pulisci i bassi inutili su tutto
> tranne basso e cassa, comprimi un po' la voce, un riverbero condiviso per voce e strumenti melodici, e
> porta tutto a -14 LUFS. Spiegami ogni passo e fermati se qualcosa non ti convince.

> Confronta il mix con gli stem originali: ho peggiorato qualcosa? Misura il picco e la loudness di
> tutte e due le versioni.

## Quando qualcosa va storto

> Annulla l'ultima cosa che hai fatto.

> Hai cambiato qualcosa che non ti avevo chiesto? Dimmi cosa e rimettilo com'era.

> Perché la traccia 4 non suona?

*`stato` e `livelli`: muto, solo, volume, strumento mancante, clip fuori posto.*
