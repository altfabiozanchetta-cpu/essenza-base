# Manuale d'uso

Essenza ha poche cose e tutte a vista. Questa guida le percorre in ordine: la finestra, le tracce,
registrare, i plugin, il mix, l'esportazione. Alla fine c'è l'elenco dei tasti.

> Ogni gesto dell'interfaccia è un **comando** di Essenza, lo stesso che usa l'AI. Per questo si può
> lavorare in tutti e due i modi, anche mescolati: muovi un fader col mouse e poi chiedi all'AI
> «quanto è alto il volume della voce?», e lei lo sa.

## La finestra

```
+--------------------------------------------------------------------+
| essenza  |< > [] Rec Loop Base Click Pre Sync  0:12.3  120 4/4  ... |  <- barra
+---------------+----------------------------------------------------+
| 1 Voce  M S R | [=======]     [========]                           |
| 2 Basso M S R |    [=====================]                         |  <- tracce
| + Traccia     |                                                    |
+---------------+----------------------------------------------------+
|  Mixer | Note | Plugin | Tastiera                                  |  <- pannello
|  ...                                                               |
+--------------------------------------------------------------------+
| Riga di stato: messaggi ed errori                                  |
+--------------------------------------------------------------------+
```

### La barra in alto

| Pulsante | Cosa fa |
|---|---|
| **\|◀** | Torna all'inizio del brano (tasto Home) |
| **▶** / **■** | Play e stop (barra spaziatrice per tutti e due) |
| **Rec** | Registra sulle tracce armate |
| **Loop** | Accende e spegne la ripetizione della zona di loop (tasto L) |
| **Base** | Acceso: mentre registri senti le altre tracce. Spento: senti solo quella che registri |
| **Click** | Metronomo |
| **Pre** | Pre-roll: una battuta (o più) di conteggio prima di registrare |
| **Sync** | Manda il clock MIDI a un'altra macchina (per chi ha drum machine o sequencer) |
| **120 4/4** | Tempo e metro: doppio clic per cambiarli |
| **Nuovo / Apri / Salva / Salva con nome** | I progetti. Nuovo e Apri chiedono conferma se hai modifiche non salvate |
| **Importa** | Mette un file audio (WAV, FLAC, MP3...) su una traccia |
| **Esporta** | Il mix finale in un file |
| **Audio** | Le impostazioni della scheda audio |
| **+ Traccia** | Una traccia nuova |

## Le tracce

Ogni riga è una traccia: a sinistra la **testa** (numero, nome, pulsanti), a destra la **timeline** con le clip.

- **Selezionare**: clic sulla testa (o frecce su e giù). La traccia selezionata è quella che
  suona la tastiera MIDI e quella su cui agiscono i tasti M, S, R.
- **M** = muto, **S** = solo, **R** = arma per registrare.
- **Rinominare**: doppio clic sul nome.
- **Tipo**: Essenza decide da sola. Una traccia con clip audio è *audio*, una con clip MIDI o uno strumento
  è *MIDI*, una vuota è *libera*. Non si mischiano: su una traccia audio non si mettono note.

### La timeline

| Gesto | Cosa fa |
|---|---|
| Trascinare una clip | La sposta, agganciata al battito (Alt per muoverla libera), anche su un'altra traccia dello stesso tipo |
| Trascinare il bordo di una clip | La accorcia o la allunga |
| Clic destro su una clip o sulla testa di una traccia | Il menu con le altre operazioni |
| Doppio clic sotto l'ultima traccia | Una traccia nuova |
| **T** | Taglia la clip selezionata dove c'è il cursore |
| **Canc** | Elimina la clip selezionata |
| Doppio clic in uno spazio vuoto di una traccia MIDI | Crea una clip MIDI e apre la scheda Note |
| **Ctrl + rotella** | Zoom |
| **Maiusc + rotella**, o la barra in fondo | Scorre avanti e indietro |
| **Tutto** | Mostra il brano intero |
| Trascinare un file audio da Esplora risorse | Lo importa nel punto dove lo lasci |

### Il righello e il loop

Il righello è la fascia sopra le tracce, con le battute.

- **Un clic** sposta il cursore in quel punto.
- **Un trascinamento** disegna la zona di loop e accende il loop: la fascia diventa ambra.
- I **bordi** della zona si trascinano. Tutto si aggancia alla battuta; tieni **Alt** per muoverti libero.
- **Doppio clic** toglie la zona.
- **L** (o Loop) accende e spegne. Acceso senza una zona, ripete il brano intero.

### La finestra Tracce

Il pulsante **Tracce** sotto le teste apre una finestra con tutte le tracce in elenco: ordine
(trascina una riga), colore (clic sul quadratino), nome (doppio clic), tipo e **riempimento**,
cioè dove la traccia suona davvero. Serve soprattutto con gli stem di Suno, quando le tracce sono tante:
si vedono subito quelle quasi vuote. Spunta quelle da togliere e clicca **Elimina spuntate**.

## Registrare

### Audio (voce, chitarra, microfono)

1. Seleziona la traccia (o creane una con **+ Traccia**).
2. Nel **Mixer**, sulla striscia della traccia, il pulsante sotto M S R mostra l'**ingresso**:
   cliccalo e scegli il canale della scheda audio (per esempio *Input 1*).
3. Premi **R**: la traccia è armata e la striscia mostra il livello dell'ingresso. Canta o suona e
   controlla che non arrivi in cima (rosso).
4. **Rec** per partire, **■** per fermare. La clip compare allo stop; il file WAV sta accanto al progetto.

Il monitor (sentire l'ingresso in cuffia mentre registri) è **spento di norma**, per evitare fischi
con microfono e casse. Si accende dal menu dell'ingresso: «Ascolta l'ingresso». Usalo solo in cuffia.

### MIDI (tastiera, tastiera a schermo)

1. Metti uno **strumento** sulla traccia (scheda **Plugin** → Strumenti → per esempio *Essenza Synth*).
2. Seleziona la traccia e suona: senti subito, senza armare.
3. **R** e **Rec** per registrare. Le note compaiono in una clip MIDI.

Una tastiera **armata** resta sulla sua traccia anche se ne selezioni un'altra: così puoi registrare il
piano e intanto guardare le altre tracce.

### In loop

Disegna una zona sul righello (almeno 2 secondi), accendi il loop, arma e premi **Rec**: Essenza
registra giro dopo giro. All'audio resta l'**ultimo giro completo**; le note MIDI di tutti i giri
si sommano in una clip. I giri precedenti restano come file `_take_N` accanto al progetto.

## La scheda Note

Seleziona una clip MIDI per vederne le note.

| Gesto | Cosa fa |
|---|---|
| Clic in uno spazio vuoto | Una nota nuova lunga un battito (tenendo premuto la sposti subito) |
| Trascinare una nota | La sposta, agganciata ai sedicesimi |
| Trascinare il bordo destro | La allunga o la accorcia |
| Clic destro su una nota | La toglie |
| Rotella | Su e giù per le ottave |
| **Quantizza 1/16** | Allinea tutte le note alla griglia |

## La scheda Tastiera

Una tastiera da suonare col **mouse** (più in basso premi il tasto, più forte suona) o coi **tasti del
computer**: A S D F G H J K sono i tasti bianchi, W E T Y U i neri. I tasti del computer
funzionano dopo aver cliccato una volta sulla tastiera; da lì le lettere suonano invece di fare
le loro scorciatoie (S, T, L), e la barra spaziatrice resta il play. Clicca altrove per riavere le scorciatoie.
**Ottava − / +** spostano i tasti del computer.

La tastiera a schermo è un ingresso come le altre: si può sceglierla nel menu dell'ingresso della
striscia, armare e registrare.

## La scheda Plugin

A sinistra la **catena** della traccia selezionata (o del master, col pulsante **Master**), a destra
la ricerca.

1. Scegli **Preferiti**, **Strumenti**, **Effetti** o **Tutti**.
2. Restringi con **categoria** (EQ, Dinamica, Riverbero...) e **produttore**, o scrivi una parte del nome.
3. **Doppio clic** (o Inserisci) per metterlo sulla traccia. La stella lo mette tra i preferiti.

Nella catena: clic sul nome apre la finestra del plugin, e si può accendere, spegnere, spostare o togliere.
Un plugin nuovo va **in fondo** alla catena; uno strumento va **in cima** (dopo l'eventuale Monitor MIDI).

**Cerca plugin** rilegge i VST3 installati: serve dopo aver installato un plugin nuovo.

### I plugin Essenza

Tutti hanno dei **preset di fabbrica** (menu in alto nella loro finestra) e puoi salvarne di tuoi.

| Plugin | A cosa serve | Preset |
|---|---|---|
| **Essenza EQ** | Equalizzatore a sei bande: togliere il fango, dare aria, tagliare i bassi inutili | Neutro, Voce, Basso, Batteria, Togli il fango, Aria, Telefono |
| **Essenza Compressore** | Rende più costante il volume, dà corpo | Voce, Pianoforte, Basso, Batteria parallela, Colla del bus, Morbido |
| **Essenza Limiter** | Sul master: impedisce di superare 0 dB e alza il volume finale | Sicurezza, Master morbido, Master forte, Streaming |
| **Essenza Riverbero** | Lo spazio intorno al suono | Voce, Pianoforte, Stanza, Sala, Scuro |
| **Essenza Spettro** | Non cambia il suono: mostra le frequenze e due VU | Essenza, Curva morbida, Specchio stereo, Mastering |
| **Essenza Synth** | Sintetizzatore a due oscillatori | Base, Basso caldo, Basso corto, Pad lento, Archi, Lead, Pizzicato, Organetto, Campana |
| **Essenza Batteria** | Otto pezzi sintetizzati sulle note GM (cassa 36, rullante 38, charleston 42/46...) | Analogica, Corta, Profonda, Leggera, Grintosa |
| **Essenza Campionatore** | Suona un file audio o una clip dalla tastiera, più acuto o più grave | Base, Colpo, Frase, Tastiera, Pad |
| **Essenza Monitor MIDI** | Mostra le note che arrivano alla traccia. Va prima dello strumento | — |

Sul pad della Batteria un clic suona il pezzo; nell'EQ i punti della curva si trascinano, la rotella cambia
la larghezza (Q), il doppio clic riporta il guadagno a zero.

### Scambiarsi i preset

I tuoi preset si possono mandare a un amico. In fondo al menu dei preset di ogni plugin ci sono due voci:

- **Esporta su file...** salva il suono che senti adesso in un file `.xml`. Di norma va sul Desktop, con il nome
  del plugin davanti, per esempio «Essenza Synth - Calimba.xml», così chi lo riceve sa dove va.
- **Importa da file...** apre un file ricevuto: il preset entra fra i **tuoi** e si carica subito. Se hai già un
  preset con quel nome, il nuovo prende un « (2)» in fondo, così il tuo non si perde. Un file di un altro plugin
  (un preset del Synth aperto nell'EQ, per esempio) viene rifiutato con un avviso.

I preset sono file nella cartella `Documenti\Essenza\Preset\<nome del plugin>`: anche copiarli lì a mano funziona.

### Il campionatore

Essenza Campionatore prende un suono (una clip del progetto o un file audio) e lo fa suonare dalla tastiera.
Sulla **nota di riferimento** (di norma **C4**, il Do centrale) il suono esce com'è; le note sopra lo alzano,
quelle sotto lo abbassano. Come un nastro: più acuto vuol dire anche **più corto**, più grave più lungo.

Per caricare un suono:

1. **Da una clip**: clic destro sulla clip audio → **Manda al campionatore** → **Traccia nuova**. Essenza crea
   sotto la clip una traccia «NOME CAMP» con il campionatore sopra e la seleziona: suona subito dalla tastiera
   (anche quella a schermo). Se una traccia ha già un campionatore, compare nello stesso menu e puoi mandare lì il suono.
   Va solo la parte della clip che si sente: se l'hai accorciata, il campionatore prende solo quel pezzo.
2. **Da un file**: nella finestra del campionatore **Apri...**, oppure trascina il file (WAV, AIFF, FLAC, Ogg) sulla finestra.

Nella finestra:

- La **forma d'onda** mostra il suono. I due bordi chiari sono **inizio** e **fine**: si trascinano col mouse.
  Un clic altrove sulla forma d'onda suona la nota di riferimento finché tieni premuto.
- **Nota** è la nota che suona il campione così com'è; **Accordatura** lo sposta in semitoni (con i centesimi).
- **Attacco, Decadimento, Sostegno, Rilascio**: come il suono entra, cala e si spegne lasciando il tasto.
- **Velocità**: quanto conta la forza con cui suoni (0 % = sempre pieno).
- **Loop**: ripete da inizio a fine finché tieni il tasto (per suoni lunghi, tipo pad).
- **Intero**: suona fino alla fine anche se lasci subito il tasto (per colpi e frasi).

I preset cambiano il **modo di suonare** (Colpo, Frase, Tastiera, Pad), non il suono caricato.
Il progetto ricorda **dove sta il file**: se lo sposti o lo cancelli, la finestra dice «manca».
I file delle clip stanno già accanto al progetto, quindi di norma non è un problema.

## Il Mixer

Una **striscia** per traccia, il **master** fisso a destra.

- **Fader**: volume. **Manopola**: pan.
- **M S R**: muto, solo, arma. Sotto, l'**ingresso**.
- Il misuratore mostra il livello; sul master non deve mai toccare la cima.

### Bus ed effetti in mandata

Un **bus** è una traccia che raccoglie il suono di altre. L'uso tipico: **un solo riverbero** per voce,
chitarre e piano, invece di un riverbero per traccia. Si fa facilmente chiedendolo all'AI
(«crea un bus riverbero e manda la voce al 20 %»), oppure coi comandi `bus_crea` e `invio_imposta`.

### Automazione

Il volume (o un parametro) che cambia nel tempo, per esempio una dissolvenza finale. Non c'è una vista
grafica: si scrive dialogando con l'AI («abbassa la voce di 3 dB tra 1:20 e 1:30»).
Finché una traccia ha automazione, il suo fader segue la curva.

## Esportare

**Esporta** → scegli nome e formato:

- **WAV**: la qualità piena, per archiviare o masterizzare altrove.
- **FLAC**: come il WAV ma più piccolo.
- **MP3**: per mandarlo in giro. Richiede `ffmpeg` installato (vedi sotto).

Si esporta ciò che si sente: le tracce mute non entrano, con il solo entrano solo quelle in solo.
Il metronomo non entra mai.

> **MP3**: Essenza usa ffmpeg, un programma gratuito. Se non c'è, l'esportazione MP3 lo dice.
> Per installarlo: apri il Prompt dei comandi e scrivi `winget install ffmpeg`, poi riavvia Essenza.

## Salvare e annullare

- **Ctrl+S** salva, **Ctrl+Maiusc+S** salva con nome. I progetti stanno in `Documenti\Essenza\Progetti`
  come file `.essenza`; i file audio registrati stanno accanto.
- **Ctrl+Z** annulla, **Ctrl+Y** (o Ctrl+Maiusc+Z) ripete. Ogni gesto è un passo, anche quelli fatti dall'AI.

## Tasti

| Tasto | Cosa fa |
|---|---|
| Barra spaziatrice | Play / stop |
| Home | Torna all'inizio |
| Frecce su e giù | Traccia precedente / successiva |
| R | Arma la traccia selezionata |
| M | Muto |
| S | Solo |
| L | Loop |
| T | Taglia la clip selezionata al cursore |
| Canc | Elimina la clip selezionata |
| Ctrl+S / Ctrl+Maiusc+S | Salva / Salva con nome |
| Ctrl+Z / Ctrl+Y | Annulla / Ripeti |
| Ctrl + rotella | Zoom della timeline |
| Maiusc + rotella | Scorre la timeline |
| Alt (trascinando sul righello) | Zona di loop senza aggancio alla battuta |
