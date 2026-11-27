# Essenza Base

DAW per Windows su Tracktion Engine v3.2 (JUCE 8), derivata da Essenza (la DAW personale di Fabio, repository a parte, remoto `essenza`).
Principi in `PIANO.md`: «meno c'è, meno si rompe». Questo file è per chi la modifica con un'AI (Claude Code o simili):
le note qui sotto vengono dallo sviluppo di Essenza, dove «Fabio» è l'utente e i 14-16/11/2026 sono le date delle prove.
Manuali per chi la usa in `docs/`, guida allo sviluppo in `docs/sviluppo.md`.

Differenze da Essenza: mappe e modelli in `Documenti\Essenza\Mappe` e `\Modelli` (`Sessione::cartellaDati`, copiati al primo avvio
dalla cartella accanto all'exe o dal sorgente), modello `standard` neutro, primo avvio senza preferenza per una scheda (salta i driver ASIO
generici e torna all'audio di Windows se la scheda non si apre), pulsante «Cerca plugin» e ricerca automatica se non si conosce nessun plugin,
il ponte `essenza-mcp.exe` (`src/ponte/Ponte.cpp`), l'installer (`installer/`), i file per l'AI (`ai/`).

## Compilare e avviare
- `.\build.ps1` (Release), `.\build.ps1 -Avvia`, `.\build.ps1 -Debug`. Prima di ricompilare chiudere Essenza
  (`Get-Process Essenza | Stop-Process`), altrimenti il linker non può sovrascrivere l'exe.
- Eseguibili: `build\release\Essenza_artefacts\Release\Essenza.exe` ed `essenza-mcp.exe`. Impostazioni in `Documenti\Essenza\Impostazioni\Settings.xml`:
  non in AppData, perché Windows reindirizza AppData per i programmi avviati da un'app in pacchetto (Claude Desktop, Claude Code) e i file sarebbero due.
  Per provare come la avvia l'utente: `Start-Process explorer.exe -ArgumentList '"<percorso dell'exe>"'`.
- Installer: `.\installer\crea.ps1` (vuole Inno Setup 6) compila, prepara i PDF dei manuali e scrive `installer\uscita\EssenzaBase-Setup-<versione>.exe`.

## Il ponte MCP
- `essenza-mcp.exe` (console, senza JUCE, httplib + json): una riga JSON-RPC da stdin → POST a `127.0.0.1:7777/mcp` → la risposta su stdout.
  Se la connessione fallisce apre Essenza (`explorer.exe "<Essenza.exe>"`, così non resta legata al processo del client) e aspetta fino a 90 s.
  Essenza.exe la cerca accanto a sé, poi nel registro (`HKCU`/`HKLM\Software\Essenza Base`, valore `Cartella`, scritto dall'installer).
- `ai/configura-claude.ps1` aggiunge il server `essenza` a `claude_desktop_config.json` (anche nella cartella del pacchetto MSIX di Claude), con una copia `.bak`.
- Le istruzioni del server (`initialize`) stanno in `ServerMcp.cpp`; la skill per Claude in `ai/skill/essenza-base/SKILL.md`.

## Regole del codice
- Ogni funzione è un **comando** del `Registro` (`src/comandi/`): nome, descrizione in italiano per Claude, schema
  dei parametri (`schema({...})`), flag `midi`, funzione che restituisce JSON. Interfaccia, MCP e mappa MIDI chiamano
  solo comandi. Un comando nuovo è automaticamente uno strumento MCP.
- Errori d'uso: `throw ErroreComando ("messaggio chiaro")`, arriva a Claude come `isError`.
- I comandi girano sul message thread (il server MCP li inoltra lì); l'Edit non è thread-safe.
- Tracce: numero da 1 o nome. Tempi in secondi. Percorsi assoluti.
- Nomi e commenti in italiano. Letterali non ASCII nell'interfaccia con `"..."_u` (sorgenti UTF-8, `/utf-8`).
- Librerie di terzi in `libs/` (non modificarle): `tracktion_engine` (sottomodulo), `asiosdk`, `header` (httplib, json).

## Interfaccia
- `src/Finestra.*` (trasporto, schede, stato), `src/ui/VistaTracce.*` (tracce e timeline), `src/ui/Pannelli.*` (Mixer, Note,
  Plugin). Ogni gesto passa da `ContestoUi::esegui`: l'errore di un comando finisce nella riga di stato.
- Ogni comando è un passo di annulla (`Registro::primaEsecuzione`).
- Timeline: Ctrl+rotella zoom, Maiusc+rotella o la barra in fondo per scorrere, «Tutto» per vedere il brano intero. Zoom e scorrimento sono solo
  della vista, non comandi.
- Loop (eccezione alla chiusura, 14/11): la zona è il loop range del motore e si salva col progetto; vuota (inizio = fine) vuol dire «non scelta».
  Pulsante Loop e tasto L = `trasporto` con `loop: "alterna"`: acceso senza zona prende il brano intero (da 0 a `edit.getLength()`, fissato in quel momento).
  Sul righello un clic sposta il cursore al rilascio, un trascinamento disegna la zona e accende il loop, i bordi (5 px) si trascinano, tutto agganciato
  alla battuta (Alt libero); doppio clic = `"togli_zona"`. Banda ambra sul righello e velo sulle tracce se acceso, grigia se spento con la zona.
  Il comando ha il flag `midi`: un tasto dell'APC può chiamare `trasporto` con `loop: "alterna"`.
- Registrare in loop (`registra`): si parte sempre dall'inizio della zona, dopo il pre-roll (il motore fa il roll-in e poi gira); se stava suonando,
  prima si ferma. Zona di almeno 2 s, o il motore non parte. Il motore divide l'audio in prese di un giro e suonerebbe la prima: allo stop
  `Sessione::recordingFinished` mette nella clip l'ultimo giro completo e toglie le prese (i file `_take_N` restano accanto al progetto;
  `setCurrentTake` del motore funziona solo con i ProjectItem). Il MIDI (`mergeRecordings` del motore) somma i giri in una clip sulla zona.
  La Base spenta tace per tutti i giri. Da provare: il 14/11 la scheda era aperta ma senza ingressi né livelli, e la registrazione in loop
  non si è potuta misurare (provati solo il rifiuto sotto i 2 s e il giro in ascolto, dalla posizione). «Salva con nome» (Ctrl+Maiusc+S) chiama `progetto_salva` con `percorso`.
- Nuovo, Apri e chiusura chiedono conferma se ci sono modifiche non salvate (`Finestra::confermaUscitaDalProgetto`). I comandi
  `progetto_nuovo` e `progetto_apri` rifiutano senza `scarta: true`. Il motore azzera il flag 200 ms dopo ogni apertura:
  una modifica fatta da uno script in quell'intervallo non risulta, quindi nelle prove aspettare dopo `progetto_apri`.
- Nel Mixer le strisce delle tracce scorrono in un `Viewport` e il master resta fisso a destra. Quando cambia la selezione,
  la striscia viene portata in vista (`PannelloMixer::mostraSelezionata`): se si vede già non si muove, altrimenti viene centrata.
- Riaprendo un file le tracce hanno gli stessi id: le strisce del Mixer restano, ma i misuratori sono nuovi e vanno riagganciati.
- Il motore mette qualsiasi clip su qualsiasi traccia: la regola è nostra (`tipoTraccia` in `Aiuti`). Una traccia è MIDI se ha
  clip MIDI o uno strumento, audio se ha clip audio, libera se è vuota. Chi aggiunge clip chiama `richiediTipo`.
- Il master non è una traccia: `mix_imposta` e i comandi `plugin_*` accettano `"master"`, `stato` e `livelli` lo riportano a parte.
  Nel motore il suono passa da catena master, volume generale e misuratore, in quest'ordine; un progetto nuovo parte a 0 dB (il motore da solo partirebbe da -3).
- Finestra Tracce (`src/ui/FinestraTracce.*`, pulsante «Tracce» sotto le teste o `tracce_finestra`): una `DocumentWindow` non modale che
  possiede la `Finestra`, aggiornata a ogni cambio come le schede. Spunta, numero, colore (clic = tavolozza), nome (doppio clic), tipo,
  riempimento; trascinando una riga si chiama `traccia_sposta`, «Elimina spuntate» chiama `traccia_rimuovi` con un elenco (un solo annulla).
  Il colore è quello della traccia nel motore (trasparente = nessuno): nome e fascia nelle teste, nome nel Mixer.
- Il riempimento (`ComandiTracce`, `infoTracce`) è la parte del brano in cui la traccia suona: finestre da 50 ms, audio sopra -50 dBFS
  (picchi per file in memoria, riletti se il file cambia), note MIDI di almeno 0,3 s. La finestra lo legge direttamente, non dal comando:
  ogni comando manda un cambio, e un comando chiamato da `aggiorna` girerebbe in tondo.
- Il gufo: `risorse/icona.png` (logo intero su piastrella scura, da cui CMake genera l'icona dell'exe e della finestra) e `risorse/gufo.png`
  (oro su trasparente, dentro l'exe come `Risorse::gufo_png`), disegnato al 6% al centro della timeline dopo le clip (`VistaTracce::disegnaFiligrana`).
- I clic simulati non arrivano alla finestra JUCE: i gesti del mouse li prova solo Fabio. Da remoto si provano i comandi via
  MCP e si guarda la finestra con `PrintWindow`.

## Progetto dagli stem
`progetto_da_cartella` riceve solo il percorso: Fabio dice «crea un progetto dalla cartella X» e non serve guardare i file. Una traccia per file, nome in maiuscolo dalle ultime parentesi, o dopo l'ultimo « - » (dal 17/11/2026 Suno scrive «Titolo - Bass.wav»)
(`BASS`, `BASS MIDI`), progetto salvato in `Documenti\Essenza\Progetti`, stem lasciati dove sono, Essenza Limiter sul master (preset Sicurezza,
che sono i suoi valori predefiniti; se manca finisce negli `avvisi`). Ordine, colori e tracce da togliere li sceglie Fabio nella finestra Tracce. I MIDI di Suno hanno centinaia di cambi di tempo: il lettore del motore lavora in battiti e li
sposterebbe, quindi si leggono in secondi con `juce::MidiFile`, a tempo di progetto fisso sulla mediana. Le tracce MIDI non hanno strumento e non suonano finché non ne ricevono uno.
Misurato su «Dove finisce il cielo»: la batteria MIDI anticipa il WAV di 150 ms, costanti per tutto il brano. È nel file, non viene corretto.

## Modelli
`progetto_da_modello` legge `modelli/<nome>.json` (cartella del sorgente, `ESSENZA_CARTELLA_MODELLI`, versionata come le mappe): tracce con
`nome`, `ingresso`, `monitor`, `plugin`. Ogni pezzo passa dai comandi `plugin_inserisci` e `traccia_ingresso` (prima lo strumento, che rende
MIDI la traccia), e ciò che non riesce va negli `avvisi` senza fermare la creazione. Il progetto è «<progetto> AAAA-MM-GG» in Progetti.
Analog Lab cambia il suo stato dopo il caricamento: il flag di modifica torna su e serve un secondo `progetto_salva` dopo un paio di secondi.
«Nuova sessione Essenza» è il flusso della skill `essenza` (in `~/.claude/skills`): se c'è un progetto aperto si chiede a Fabio.

## Registrazione ed esportazione
- `src/comandi/ComandiRegistrazione.*`: `ingressi`, `ingresso_stereo`, `traccia_ingresso`, `traccia_arm`, `registra_base`, `registra`,
  `esporta`. Tasto R = arm della traccia selezionata. Le clip compaiono allo stop, i file accanto al progetto.
- L'ingresso è una proprietà della traccia (`essenzaIngresso`, si salva col progetto) e si collega al motore solo quando è armata. Sulla
  striscia il pulsante sotto M S R mostra l'ingresso e apre il menu; armata su audio, la striscia misura l'ingresso e non la traccia.
- Le coppie stereo valgono per tutta la scheda e stanno in `Settings.xml`: i canali singoli spariscono e la traccia va riassegnata.
- Anche i canali accesi della scheda stanno lì (`audiosettings_ASIO`, `outEnabled`/`inEnabled`): il 14/11/2026 erano tutti a 0, Essenza taceva
  con la Focusrite aperta e gli ingressi audio non comparivano. La causa non si è trovata; `Finestra::accendiCanaliAudio` (nel timer) riaccende ogni canale spento.
- Il monitor audio è spento di norma: il modo automatico del motore ascolterebbe l'ingresso appena armato, con rischio di innesco.
- Pulsante Base (`registra_base`): spento, le tracce non armate restano mute finché si registra (`BaseInRegistrazione`). Il motore non ha
  un altro modo: per questo non si salva durante una registrazione. La traccia armata fa sentire le sue clip già presenti.
- `metronomo` (salvato col progetto, tranne il volume che il motore ricorda anche nelle impostazioni) e `preroll` (il count-in del motore: sta nelle
  impostazioni, vale per tutti i progetti, torna indietro e registra solo dal punto di partenza; lo stop durante il pre-roll non crea clip). Nelle prove
  rimettere volume e pre-roll com'erano. Il click non entra nelle esportazioni; va 2 ms circa prima delle tracce (misurato sul Loopback).
- Una tastiera armata resta sulla sua traccia anche cambiando selezione (`MappeMidi::collegaIngressi`).
- `stato.audio.latenza` riporta quanto dichiara il driver. Il motore rimette già la clip al suo posto togliendo ingresso + uscita.
- Misura senza mani: click a tempi esatti su una traccia, registrati dall'ingresso `Loopback 1` su un'altra, e confronto dei campioni.
  Il Loopback raccoglie tutto l'audio del PC, anche quello che Fabio sta suonando: avvisarlo, e per dire se una traccia suona usare `livelli`.
- Il render ignora mute e solo delle tracce che riceve: `esporta` passa solo quelle che si sentono. Con `secco` niente plugin né volumi.

## Mix
- Un bus (`bus_crea`) è una traccia con un `AuxReturnPlugin` in cima: `tipoTraccia` dice `bus`, niente clip né arm, la striscia nasconde R e ingresso. Resta isolato dal solo.
  `invio_imposta` mette un `AuxSendPlugin` subito dopo il volume, quindi dopo il fader. `pluginUtente` nasconde invii e ritorni dalla numerazione. `traccia_rimuovi` su un bus toglie gli invii.
- L'automazione (`automazione_scrivi`, `_leggi`, `_cancella`) è la curva del motore: per volume e invio la retta è sulla corsa del fader, non in dB. Finché ci sono punti, fader e `mix_imposta` non durano.
  Non c'è una vista grafica, per scelta: per ora è un lavoro da dialogo.
- `renderizza` usa `Renderer::RenderTask` perché l'overload con i `Parameters` chiede una finestra di avanzamento che il nostro `UIBehaviour` non ha. Su un file esistente il render non scrive e non lo
  dice: `esporta` passa sempre da un WAV temporaneo accanto. `coda_s` allunga il render; di norma 3 s se c'è un bus.
- `analizza` rende a 32 bit in virgola mobile, altrimenti ciò che supera 0 dB sarebbe già tagliato. `Loudness.*` calcola BS.1770 ed EBU R128, verificato su ffmpeg entro 0,1 LU. MP3 solo con ffmpeg nel PATH.
- La legge del pan è quella predefinita del motore, lineare: al centro 0 dB, tutto da un lato +6 dB sul canale che resta.

## Plugin
- Solo VST3. La scansione (`plugin_scansiona`) gira su un thread e apre i file in un processo figlio, cioè Essenza stessa
  lanciata con `--PluginScan`: per questo `moreThanOneInstanceAllowed` lo ammette e `initialise` esce subito.
- L'elenco trovato è in `Settings.xml`, i preferiti in `preferiti.json` nella stessa cartella.
- Nella scheda Plugin si sceglie senza ricordare i nomi: Preferiti / Strumenti / Effetti / Tutti, poi categoria (VST3 detta in italiano, `nomeCategoria`)
  e produttore, la stella sulla riga per i preferiti. Si apre su Strumenti per una traccia vuota o MIDI senza strumento, su Effetti altrimenti.
  Il pannello carica tutto l'elenco una volta (`plugin_elenca` con `tutti`) e filtra da sé; lo ricarica quando cambia il numero di plugin noti.
  `plugin_elenca` senza filtro mostra solo i preferiti: è per Claude, non per l'interfaccia.
- I plugin di una traccia si numerano da 1 senza contare volume e misuratore. Parametri da 0 a 1, oppure in `plugin_imposta` un testo
  convertito dal plugin stesso (`stringToValue` del parametro): i nostri lo leggono con `essenza::daTesto` (virgola, k, ms/s, %), i plugin di terzi a modo loro.
- Il caricamento di un plugin blocca il message thread: per questo il server MCP aspetta i comandi fino a 2 minuti.

## I nostri plugin
- In `plugins/<nome>/`, target dello stesso CMake (JUCE `juce_add_plugin`, solo VST3). `build.ps1` copia i `.vst3` in `Documenti\Essenza\VST3`, che
  la scansione guarda oltre alle cartelle di sistema: `Common Files\VST3` vuole l'amministratore. Per gli altri DAW Fabio li copia lì a mano.
- `plugins/spettro` (Essenza Spettro): 16 bande ISO a 2/3 di ottava (due passa-banda in cascata per banda) e due VU a lancetta. L'audio passa intatto;
  il thread audio scrive in atomici il massimo dall'ultima lettura e l'interfaccia li legge a 50 Hz. Un seno a fondo scala segna 0 dB; 0 VU = `riferimento` dBFS.
  Preset di fabbrica = programmi del plugin (`plugin_preset` li vede); quelli di Fabio sono XML in `Documenti\Essenza\Preset\Essenza Spettro`.
- `plugins/comune`: colori, numeri all'italiana, `Stile` (manopole, menu, pulsanti), `Preset` e `BarraPreset` (di fabbrica + XML in
  `Documenti\Essenza\Preset\<plugin>`). I sorgenti si aggiungono al `target_sources` di ogni plugin. Lo Spettro, nato prima, ha ancora il suo stile
  ma dal 27/11 usa `Preset` e `BarraPreset` comuni.
- Scambio dei preset (27/11, da Essenza): in fondo al menu dei preset «Esporta su file...» (lo stato attuale in un XML, di norma sul Desktop come
  «<plugin> - <nome>.xml») e «Importa da file...». `Preset::importa` accetta solo un XML la cui radice è il tipo dello stato del plugin (`Synth`,
  `EQ`, `Spettro`...: tutti diversi), toglie «<plugin> - » dal nome, aggiunge « (2)» se il nome è già preso da un file diverso, scrive `preset`
  col nome nuovo e carica. Gli errori in un `AlertWindow`.
- `plugins/eq` (Essenza EQ): sei biquad RBJ in doppia precisione, la 1 e la 6 scelgono Taglio (12 dB/ottava) / Scaffale / Campana, le altre sono
  campane; ingresso e uscita da -24 a +24 dB. Mono o stereo secondo il bus. Una banda spenta ha coefficienti neutri e continua a girare, così non scatta.
  La curva si disegna con gli stessi coefficienti dell'audio; i punti si trascinano, rotella = Q, doppio clic = guadagno a zero.
- `plugins/riverbero` (Essenza Riverbero): pre-ritardo, il `juce::Reverb` (Freeverb) a solo bagnato, passa-alto e passa-basso sul riverbero, poi il mix
  (asciutto pieno fino al 50 %, bagnato pieno dal 50 %). Accetta anche mono in ingresso e stereo in uscita. Misurato: a mix 100 % il rumore rosa esce
  allo stesso livello, L e R del riverbero hanno correlazione 0, la coda disegnata (`coda()`) sta entro il 2 % del RT60 misurato.
  Un programma uguale a quello corrente chiesto dall'host (`plugin_preset`) non viene riapplicato: dal menu del plugin sì.
- `plugins/compressore` (Essenza Compressore): rilevatore di picco unico per i due canali, ginocchio morbido (`uscitaDb`), attacco e rilascio sulla
  riduzione in dB, guadagno di compenso, mix parallelo. Misurato con seni a gradini: esatto sotto soglia, sopra comprime 0,5-0,7 dB meno della curva
  statica (l'attacco non insegue del tutto i picchi del seno).
- `plugins/limiter` (Essenza Limiter): anticipo fisso di 1,5 ms dichiarato con `setLatencySamples` (il motore lo compensa: misurato). Minimo della
  richiesta sulla finestra, rilascio, media sulla stessa finestra, audio in ritardo di finestra - 1: così la media non supera mai la richiesta e il
  tetto regge senza il taglio di sicurezza (misurato: +18 dB su rumore rosa, picco in uscita -1,0, nessuna serie di campioni tagliati).
- `plugins/synth` (Essenza Synth): voci nostre (non `juce::Synthesiser`, per mono, legato e glide), oscillatori PolyBLEP, filtro SVF TPT (il
  passa-basso 24 è due stadi, la risonanza sta sul primo), inviluppi esponenziali che ripartono dal livello in cui sono. Taglio e intonazione si
  ricalcolano ogni 16 campioni, LFO e modulazioni globali ogni 32. Preset di fabbrica = differenze dai valori predefiniti. Misurato: La4 e La2
  intonati, aliasing del Do7 a -82 dB sotto la fondamentale, filtro entro 1 dB dalle formule nelle quattro forme, glide e furto di voce a posto.
  Una nota sola esce a circa -12 dBFS, otto voci di pad a -2.
- `plugins/batteria` (Essenza Batteria): otto pezzi tutti sintetizzati (niente campioni) sulle note GM: cassa 36, rullante 38, battimani 39,
  charleston chiuso 42 (soffoca l'aperto) e aperto 46, tom basso 45, tom alto 50, piatto 49; le varianti GM vicine vanno al pezzo più simile
  (`pezzoDellaNota`). Per pezzo livello (-30 = spento), accordatura, lunghezza; in uscita grinta e volume. Un pezzo suona un colpo alla volta.
  I livelli di base (`base` in `Tamburi.h`) sono misurati: a velocità piena picchi da -6 (cassa) a -12 dBFS (charleston). Un clic sul pad lo suona.
- `comune/Svf.h`: il filtro a variabili di stato di synth e batteria.
- `comune/Storia`: gli ultimi 5 secondi di riduzione (oro, dall'alto) e livello in ingresso (grigio, solo contesto), più `alza` e `leggi` per gli atomici.
- `plugins/monitor` (Essenza Monitor MIDI, eccezione alla chiusura chiesta da Fabio il 14/11): un effetto con ingresso e uscita MIDI che lascia
  passare audio e MIDI così come sono; va prima dello strumento (il motore dà a ogni plugin il MIDI uscito dal precedente, e uno strumento non ne fa uscire): `plugin_inserisci`
  senza `posizione` lo mette in cima e mette gli strumenti subito dopo i monitor in cima. Il thread audio copia
  ogni messaggio in una coda a capacità fissa (`AbstractFifo`, niente allocazioni); un timer del processore sul message thread, anche a finestra
  chiusa, la svuota 30 volte al secondo, applica i filtri di cattura e scrive `Documenti\Essenza\Log MIDI\corrente-<n>.jsonl` (una riga JSON per
  messaggio; oltre 4 MB diventa `.1.jsonl`). I filtri sono parametri (tipi, canale, intervallo di note, numero CC, clock e active sensing spenti di
  norma, pausa): Claude li cambia con `plugin_imposta` e i nomi delle note si scrivono anche come «C4». Salva, Cancella, contatori e messaggi al
  secondo sono dell'interfaccia; Salva scrive testo, CSV (col punto e virgola) o JSON nella stessa cartella con data e ora nel nome.
  **Perché un file e non i parametri**: un VST3 non ha un canale per mandare testo all'host, e un plugin è un'altra DLL. Il file è leggibile anche
  da fuori, sopravvive a una chiusura e non chiede niente al motore. Il numero `<n>` sta nel parametro «Log» (non automatizzabile: `plugin_parametri`
  non lo mostra), lo sceglie il plugin a caso e lo cambia se un altro monitor dello stesso processo lo usa già; il file riparte vuoto a ogni
  caricamento e con Cancella. `midi_log` (`ComandiLogMidi`) trova il monitor sulla traccia, legge «Log» dall'istanza JUCE e il file; senza traccia
  prende il `corrente-*.jsonl` scritto per ultimo. La durata del riassunto è del trasporto se tutti i messaggi sono a trasporto in moto (un render
  corre più veloce dell'orologio), altrimenti dell'orologio del PC. Provato con un render (`esporta`): note, tempi e battute giuste, filtri del plugin
  e di `midi_log`, il synth dopo il monitor suona uguale. Provate solo le note: CC, pitch bend, aftertouch e program change in VST3 viaggiano come
  parametri emulati da JUCE e il SysEx come evento dati (non provati: le clip di Essenza non hanno CC, e loopMIDI ha una mappa e non arriva
  alla traccia); clock e start/stop il formato non li porta. Il motore toglie le note ripetute e aggiunge «tutte le note spente» quando il trasporto salta: il monitor mostra ciò che
  arriva davvero al plugin.
- `plugins/campionatore` (Essenza Campionatore, eccezione alla chiusura chiesta da Fabio il 23/11): un file audio suonato dal MIDI, 24 voci.
  Sulla `Nota` (C4 di norma) esce com'è, le altre lo ricampionano come un nastro (Hermite a 4 punti, niente time-stretch); inizio e fine
  (frazioni della parte caricata, trascinabili sulla forma d'onda), Loop (da inizio a fine finché il tasto è giù, anche nel rilascio), Intero
  (fino alla fine anche lasciando il tasto), ADSR come il synth, velocità, pedale, pitch bend ±2. 3 ms di dissolvenza prima della fine.
  I preset sono il modo di suonare: non toccano campione, nota, accordatura, inizio e fine. Il campione è in memoria (al massimo 10 minuti);
  lo stato ricorda file, `inizioFile` e `durataFile` e lo rilegge riaprendo il progetto; se il file manca la finestra dice «manca».
  Si carica con «Apri...», trascinando un file sulla finestra, o da Essenza con `campionatore_carica` (clip audio o file; senza `traccia`
  crea «<NOME> CAMP» sotto la clip, con il plugin, e la seleziona), che nell'interfaccia è il clic destro sulla clip «Manda al campionatore».
  Come per il Monitor, il canale è un file: Essenza scrive `Documenti\Essenza\Campionatore\richiesta-<casella>.json` (`file`, `inizio`, `durata`
  in secondi; `togli`), dove la casella è il parametro «Casella» scelto dal plugin. Poi cambia il parametro «Campione»: il plugin legge
  la richiesta nella stessa chiamata (sul message thread) e il testo di «Campione» dice cosa ha caricato o «non caricato: motivo», che il comando
  riporta. Se no la legge il suo timer (10 Hz). «Casella» e «Campione» non sono automatizzabili, quindi `plugin_parametri` non li mostra.
  Un cambio di campione ferma le voci (il thread audio lo vede con uno SpinLock tentato: se è occupato, un blocco di silenzio).
  Misurato con un render: La 440 su C4, C5, D4, A3 entro 0,1 Hz anche da un file a 44,1 kHz, rilascio, Intero, Loop, la parte di una clip
  accorciata e la riapertura del progetto. Finestra vista con `PrintWindow`; il suono a mano e il menu della clip li prova Fabio.
- Tracktion aggiunge ai plugin esterni i parametri «Dry Level» e «Wet Level» (1 e 2 in `plugin_parametri`): i nostri partono dal 3.
- Il render del motore esce 2 campioni in ritardo anche senza plugin: nei confronti campione per campione va tolto.
- Prova senza mani: un WAV di prova, il plugin sulla traccia, volume della traccia a -60 (il plugin sta prima del fader), `plugin_finestra` e `PrintWindow`
  sulla finestra del plugin. Per un filtro: un impulso, `esporta`, FFT e confronto con le formule (l'EQ è risultato entro 0,02 dB).

## MIDI
- Le mappe sono in `mappe/*.json`, una per dispositivo (nome esatto della porta), versionate con il progetto. Il formato è
  descritto nel comando `mappa_imposta`. Da un controllo si possono chiamare solo i comandi con il flag `midi`.
- Un dispositivo senza mappa è una tastiera; con la mappa lo è solo se ha `"tastiera": true`. Le note delle tastiere
  vanno alla traccia selezionata, con il monitor sempre acceso. Se la traccia ha scelto una tastiera precisa con `traccia_ingresso`,
  la suona solo quella e le altre restano staccate (`MappeMidi::collegaIngressi`): ciò che si sente è ciò che si registra.
- All'avvio l'APC sorride per 15 secondi (`avvio` nella sua mappa): giallo se porta MIDI e scheda audio sono aperte, rosso se
  la scheda audio non lo è; nessuno smile vuol dire che la porta MIDI non si è aperta. I tasti funzionano anche durante.
- Se una porta d'ingresso non si apre anche una volta sola, il motore la disattiva e scrive `enabled="0"` in `Settings.xml` (`midiin_<nome>`):
  da lì sparisce da `ingressi` e dal menu della striscia, ma resta nelle Impostazioni audio di JUCE. Essenza non disattiva mai un ingresso:
  `MappeMidi::riattivaIngressi` le riaccende all'avvio e quando cambiano le porte del motore (successo alla Rock Jam e a loopMIDI il 14/11/2026).
  Il motore scrive `Settings.xml` con calma: per sapere se una porta è attiva chiedere `midi_dispositivi`, non leggere il file.
- Non mettere `ritorno` su una porta che è anche `tastiera` e loopback (loopMIDI): i LED tornerebbero come note.
- `midi_clock` e il pulsante Sync mandano il clock del motore, porta per porta (in `Settings.xml`), solo a trasporto in moto. La porta dei LED la tiene `MappeMidi` e nel motore è disattivata:
  lì il clock non può passare e il comando rifiuta. Sotto tempo -0,25 s il dispatcher del motore scarta i messaggi del clock, tra -0,25 e 0 li accumula: se il pre-roll parte da prima di 0
  la superficie non riceve Start né Stop, e a 0 arriva una raffica di clock. Si risolverebbe solo con un generatore nostro su un thread a parte, che per ora non c'è.
- Prove senza mani e senza orecchie: note simulate sulla porta loopMIDI e `livelli` per misurare se una traccia suona.
- Tastiera a schermo (eccezione alla chiusura chiesta da Fabio il 16/11, per chi non ha niente collegato): scheda «Tastiera» (`PannelloTastiera`),
  `juce::MidiKeyboardComponent` che manda le note all'ingresso virtuale del motore «Tastiera a schermo» (`nomeTastieraSchermo`, creato da
  `MappeMidi::creaTastieraSchermo`, il motore ne ricorda il nome in `Settings.xml`). `MappeMidi::eTastiera (InputDevice&)` lo tratta come una tastiera:
  suona la traccia selezionata, compare in `ingressi` e nel menu della striscia, si arma e registra. Mouse: più in basso sul tasto, più forte. Coi tasti
  del computer (A S D F... dal Do dell'ottava scelta) solo quando la tastiera ha il fuoco: lì le lettere suonano invece di fare S, T, L; la barra resta il play.
  Note spente cambiando traccia o scheda. Provati da remoto solo `ingressi`, `traccia_ingresso` e l'arm: il suono lo prova Fabio.

## MCP
Server Streamable HTTP su `http://127.0.0.1:7777/mcp`, attivo quando Essenza è aperta; registrato in `.mcp.json`.
Prova manuale con PowerShell: POST JSON-RPC (`initialize`, `tools/list`, `tools/call`).
