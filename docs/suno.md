# Essenza e Suno

Dagli stem di un brano di Suno a un mix più pulito, passo per passo. Ogni passo si può fare in due modi:
**con Claude** (scrivi la frase, fa lui) o **a mano** (col mouse). Si possono mescolare.

Cosa aspettarsi: Suno consegna un brano già mixato. Separato in stem, ogni pezzo porta con sé un po' degli
altri e qualche difetto della generazione: alti metallici, bassi impastati, voce sabbiosa. Con Essenza non si
rifà il brano: lo si **ripulisce** traccia per traccia e si decide il **bilanciamento**, cioè chi sta davanti e chi dietro.

## 1. Scaricare gli stem da Suno

1. Su Suno apri il brano, menu **⋯** → **Scarica** (*Download*).
2. Scegli **Stem** (*Stems*) in **WAV**. Suno separa il brano in fino a 12 tracce: voce, cori, batteria,
   basso, chitarra, tastiere, archi, fiati, synth, percussioni, effetti. Se c'è l'opzione, scarica anche il **MIDI**.
3. Suno mette tutto in uno ZIP: **estrailo** (clic destro → Estrai tutto) in una cartella sua, per esempio
   `Musica\Suno\Il mio brano Stems`.

Gli stem e il MIDI dipendono dal tuo piano Suno e possono costare crediti: controlla sul sito. Le opzioni cambiano
nome di tanto in tanto, ma si trovano sempre nel menu di download del brano.

**Non rinominare i file.** Suno li chiama così (le versioni più recenti):

```
Il mio brano - Vocals.wav
Il mio brano - Backing Vocals.wav
Il mio brano - Drums.wav
Il mio brano - Drums.mid
Il mio brano - Bass.wav
Il mio brano - Bass.mid
...
```

oppure, negli stem scaricati prima di novembre 2026, `Il mio brano (Vocals).wav`. Essenza usa la parola dopo l'ultimo
trattino (o tra le ultime parentesi) come nome della traccia: `VOCALS`, `DRUMS`, `DRUMS MIDI`.

Suno fa gli stem in **due prese** (due separazioni leggermente diverse) e le scarica in due cartelle, la seconda con
«(1)» nel nome. Ne basta una: di solito la prima.

## 2. Creare il progetto

### Con Claude

> Crea un progetto dalla cartella C:\Users\Nome\Music\Suno\Il mio brano Stems

Claude chiama `progetto_da_cartella` e in pochi secondi hai:

- una traccia per ogni file, tutte allineate dall'inizio;
- i file **MIDI** su tracce a parte, con il tempo del brano preso dal MIDI;
- **Essenza Limiter** sul master con il preset *Sicurezza*, che impedisce di superare 0 dB: la somma degli
  stem a volte è più forte del brano originale;
- il progetto salvato in `Documenti\Essenza\Progetti` con il nome del brano. I file degli stem restano dove sono:
  **non spostare la cartella**, o il progetto non li ritrova.

### A mano

1. **Nuovo** per un progetto vuoto.
2. In Esplora risorse apri la cartella degli stem, seleziona tutti i **.wav** (Ctrl+A, poi togli i .mid con Ctrl+clic).
3. Trascinali nella finestra di Essenza, **sotto l'ultima traccia e a sinistra, sopra le teste delle tracce**:
   così ogni file diventa una traccia nuova e parte da zero.
4. Scheda **Plugin** → **Master** → cerca *Essenza Limiter* → doppio clic. Nella sua finestra scegli il preset **Sicurezza**.
5. **Salva con nome**.

Il MIDI a mano non si importa: serve Claude, oppure lascialo stare (per il mix non serve).

## 3. Ascoltare e fare ordine

Prima di toccare qualunque effetto, **ascolta il brano intero** con tutte le tracce, al volume a cui
lo ascolteresti di solito. Poi:

### Togliere le tracce quasi vuote

Suno crea stem anche per strumenti che suonano due secondi in tutto il brano, o per niente.

**Con Claude:**

> Quali tracce suonano poco? Proponimi quali togliere, ma non toglierle ancora.

Claude ti dice, per esempio, «WOODWINDS suona il 2 % del brano, FX il 4 %». Ascoltale in **solo** (S) prima di decidere:
un colpo di piatto o un effetto può essere poco ma importante.

> Togli WOODWINDS, tieni FX.

**A mano:** pulsante **Tracce** sotto le teste. La colonna **riempimento** dice quanto suona ogni traccia.
Spunta quelle da togliere → **Elimina spuntate**. Si annulla con Ctrl+Z, e i file restano sul disco.

### Ordine e colori

Un ordine che aiuta: dal basso all'alto, dalla ritmica alla melodia.

> Metti in ordine: batteria, percussioni, basso, chitarra, tastiere, archi, synth, cori, voce.
> Batteria e percussioni rosse, basso arancio, strumenti verdi, voci azzurre.

A mano: nella finestra **Tracce** trascina le righe e clicca il quadratino del colore.

### Le tracce MIDI

Le tracce `... MIDI` **non suonano**: sono le note, senza uno strumento. Servono se vuoi
**rinforzare o sostituire** una parte (vedi il passo 8). Per il mix puoi lasciarle mute o toglierle.

## 4. Il primo bilanciamento (solo volumi)

Il passo più importante, e quello che si salta più spesso. **Niente effetti**: solo i fader nel **Mixer**.

1. Parti dalla **voce**: è quella che conta. Lasciala a 0 dB.
2. Porta **batteria** e **basso** fino a sentirli bene sotto la voce, non sopra.
3. Aggiungi gli altri uno alla volta, finché la voce resta chiara.
4. Guarda il misuratore del **master**: non deve toccare la cima. Se la tocca, abbassa tutto di qualche dB
   (o abbassa il master).

**Con Claude**, digli cosa senti: Claude non sente, ma sa misurare e regolare.

> La voce è un po' coperta dalle chitarre. Abbassa le chitarre di 2 dB.

> Quale traccia pesa di più nel mix?

Il **pan** (la manopola sopra il fader) apre il mix: le chitarre una un po' a sinistra e una un po' a destra,
i cori ai lati, voce, basso e cassa al centro.

> Allarga un po' il mix: chitarra a sinistra 30 %, tastiere a destra 30 %, cori un po' ai lati.

## 5. Ripulire traccia per traccia

Qui entrano gli effetti. La regola: **poco**. Un effetto che si nota troppo è un effetto di troppo.
Ascolta sempre il prima e il dopo: nella catena dei plugin puoi spegnere e riaccendere ogni plugin.

### La ricetta di base

| Stem | Problema tipico di Suno | Cosa fare |
|---|---|---|
| **VOCALS** (voce) | Sabbiosa, sibilante, a volte metallica negli alti | EQ preset **Voce** (taglia sotto 80 Hz, toglie un po' di 250 Hz, apre la presenza); se è ancora tagliente, abbassa la banda 5 (intorno a 6-7 kHz). Poi Compressore preset **Voce** |
| **BACKING VOCALS** (cori) | Si mescolano con la voce | EQ: taglio sotto 150 Hz, un po' meno alti della voce. Compressore **Morbido**. Volume più basso della voce, pan ai lati |
| **DRUMS** (batteria) | Piatti aspri, cassa impastata col basso | EQ preset **Batteria**. Compressore preset **Batteria parallela** (dà corpo senza schiacciare) |
| **BASS** (basso) | Rimbomba, impasta tutto | EQ preset **Basso** o **Togli il fango**. Compressore preset **Basso** |
| **GUITAR**, **KEYBOARD**, **STRINGS**, **SYNTH** | Tutti occupano gli stessi medi, e portano bassi inutili | EQ: banda 1 su **Taglio** a 100-150 Hz, preset **Togli il fango** se impastano. Niente compressore, di solito |
| **PERCUSSION**, **FX** | Rumore di separazione | EQ: taglio sotto 150-200 Hz. Volume basso |

### Con Claude

Una traccia alla volta, ascoltando:

> Sulla voce metti Essenza EQ con il preset Voce e Essenza Compressore con il preset Voce. Aprimi la finestra dell'EQ.

> Gli alti della voce pungono ancora. Abbassa un po' la zona intorno a 6 kHz.

> Sulla batteria EQ preset Batteria e compressore preset Batteria parallela.

> Su chitarra, tastiere, archi e synth metti un EQ che tagli sotto 120 Hz.

Oppure tutto insieme, quando ti fidi:

> Fai una prima pulizia di tutti gli stem con i plugin Essenza, secondo il tipo di strumento. Usa i preset, poi
> dimmi cosa hai messo su ogni traccia.

### A mano

1. Seleziona la traccia, scheda **Plugin** → **Effetti** → *Essenza EQ* → doppio clic.
2. Clic sul nome del plugin nella catena per aprire la finestra. In alto il menu dei **preset**: scegli quello giusto.
3. Nella curva: trascina i punti per spostare frequenza e guadagno, la rotella cambia la larghezza,
   doppio clic riporta una banda a zero. Le bande 1 e 6 possono diventare **Taglio**, **Scaffale** o **Campana**.
4. Poi *Essenza Compressore*, sempre dal suo preset. L'indicatore di **riduzione** dice quanto sta lavorando:
   sulla voce 3-6 dB nei punti forti va bene, di più comincia a sentirsi.

### Come si riconosce un problema

| Quello che senti | Dove sta | Cosa provare |
|---|---|---|
| Rimbomba, «impasta», poco chiaro | 200-400 Hz | Togli 2-4 dB lì (preset *Togli il fango*) |
| Nasale, «telefono» | 800 Hz - 1,5 kHz | Togli 2 dB |
| Pungente, stanca le orecchie | 3-7 kHz | Togli 1-3 dB |
| Sibilanti forti (le «s») | 6-9 kHz sulla voce | Togli 2-3 dB in una campana stretta |
| Spento, chiuso | sopra 10 kHz | Preset *Aria*, o +2 dB con uno scaffale |
| Fruscio, «acqua» metallica (artefatti di Suno) | 8-14 kHz | Abbassa invece di alzare: meno alti, non più alti |

Regola d'oro: **togliere** prima di **aggiungere**. Se una cosa è coperta, di solito conviene abbassare
ciò che la copre.

## 6. Lo spazio: un riverbero condiviso

Gli stem di Suno hanno già un loro riverbero. Spesso non ne serve altro; quando serve, **uno solo**, condiviso,
dà al brano un ambiente unico (un riverbero diverso su ogni traccia lo fa sembrare un collage).

**Con Claude:**

> Crea un bus riverbero con Essenza Riverbero preset Sala. Manda la voce a -14 dB, cori e archi a -18 dB.
> La batteria e il basso no.

> Il riverbero sulla voce si sente troppo, abbassalo di 3 dB.

**A mano:** per i bus serve Claude (comandi `bus_crea` e `invio_imposta`); senza Claude puoi mettere
*Essenza Riverbero* direttamente sulla voce, con il **mix** basso (15-25 %).

## 7. Il master e il volume finale

Sul master c'è già **Essenza Limiter** in *Sicurezza*: tiene i picchi sotto 0 dB, ma non alza il volume.

### Misurare

> Il brano è troppo forte o troppo piano per lo streaming?

Claude esegue `analizza` e ti dà:

- **LUFS integrati**: il volume medio percepito. Spotify, YouTube e simili portano tutto intorno a **-14 LUFS**:
  un brano più forte viene abbassato, uno più piano rischia di sembrare debole.
- **Picco vero** (*true peak*): deve stare sotto **-1 dB**, o nella conversione in MP3 può distorcere.
- **Campioni tagliati**: devono essere **zero**.
- **LRA**: quanto varia il volume tra le parti piano e forte. 5-10 è tipico per il pop.

### Alzare

> Porta il mix intorno a -14 LUFS con il picco vero sotto -1 dB.

Claude cambia il Limiter in *Streaming* o *Master morbido*, ritocca il guadagno e **rimisura**.

A mano: finestra del Limiter → preset **Streaming** (+2 dB, tetto -1,5) o **Master morbido** (+3 dB, tetto -1).
*Master forte* (+6 dB) solo per generi molto compressi, e ascoltando bene: se la batteria perde colpo, è troppo.

Se ti va, mettici anche **Essenza Spettro** (dopo il Limiter): non cambia il suono, ma mostra come si
distribuiscono le frequenze e i VU. Il preset *Mastering* è fatto per questo.

## 8. Rinforzare con il MIDI (facoltativo)

Se una parte degli stem è troppo sporca, le note MIDI di Suno permettono di **suonarla di nuovo** con uno strumento pulito,
da mettere sotto lo stem o al suo posto.

> Sulla traccia BASS MIDI metti Essenza Synth con il preset Basso caldo e fammi sentire com'è insieme al basso originale.

> Sulla traccia DRUMS MIDI metti Essenza Batteria preset Profonda, volume -12 dB, sotto la batteria di Suno.

Attenzione: il MIDI di Suno non sempre combacia con l'audio. Può essere un po' in anticipo o in ritardo
(su un brano di prova la batteria MIDI anticipava l'audio di 150 millisecondi, costante dall'inizio alla fine), o avere note in più.
Ascolta le due tracce insieme: se senti un effetto «eco» o «flanger», non sono allineate. Chiedi:

> Sposta la clip di DRUMS MIDI di 150 millisecondi più avanti.

## 9. Esportare

> Esporta il mix in WAV nella cartella Musica, con 3 secondi di coda.

> E anche un MP3 per mandarlo su Telegram.

A mano: **Esporta**, scegli nome e formato. Si esporta ciò che si sente: controlla che non ci siano tracce in solo.
L'MP3 richiede ffmpeg (vedi il [Manuale d'uso](uso.md#esportare)).

Ultimo controllo, sempre:

> Analizza il file che hai appena esportato.

## Un esempio completo

Una sessione tipo, dall'inizio alla fine. Il brano e i numeri sono d'esempio; le risposte di Claude sono riassunte.

1. **Tu:** *Crea un progetto dalla cartella C:\Users\Nome\Music\Suno\Notte di città Stems*
   **Claude:** Progetto «Notte di città» con 14 tracce (9 audio, 5 MIDI), tempo 92 bpm, Limiter sul master.
2. **Tu:** *Quali tracce suonano poco?*
   **Claude:** WOODWINDS 1 %, BRASS 3 %, FX 6 %. Le altre sopra il 40 %.
3. **Tu:** *(ascolti in solo)* *Togli WOODWINDS e BRASS, tieni FX. Metti le tracce MIDI in fondo e mutale.*
4. **Tu:** *Quanto è forte adesso? E chi pesa di più?*
   **Claude:** -11,2 LUFS, picco vero +0,4 dB (il Limiter lo riporta a -0,3). Pesano di più DRUMS e BASS.
5. **Tu:** *Abbassa batteria e basso di 2 dB. Poi pulisci gli stem con i plugin Essenza secondo lo strumento.*
   **Claude:** Elenco di cosa ha messo su ogni traccia.
6. **Tu:** *(ascolti)* *La voce adesso è troppo brillante, togli metà degli alti che hai aggiunto.*
7. **Tu:** *Bus riverbero Sala, voce a -14 e archi a -18.*
8. **Tu:** *Porta tutto a -14 LUFS, picco vero sotto -1.*
   **Claude:** Limiter su Streaming con +1,5 dB: -14,1 LUFS, picco vero -1,3 dB, nessun campione tagliato.
9. **Tu:** *Salva ed esporta WAV e MP3 in Musica.*

## Errori comuni

- **Troppi effetti.** Se dopo un'ora il brano suona peggio dell'originale, spegni tutti i plugin di una traccia
  e riascolta: a volte lo stem andava già bene.
- **Giudicare in solo.** Una traccia può sembrare brutta da sola e funzionare benissimo nel mix. Decidi
  ascoltando tutto insieme; il solo serve a trovare i problemi, non a giudicarli.
- **Più forte = più bello.** L'orecchio preferisce sempre la versione più forte. Per confrontare il prima e il dopo,
  porta le due versioni allo stesso volume.
- **Ascoltare troppo a lungo.** Dopo un'ora l'orecchio si stanca e non è più affidabile: fai una pausa e
  riascolta il giorno dopo, magari su casse diverse (cuffie, telefono, auto).
- **Spostare la cartella degli stem** dopo aver creato il progetto: il progetto non trova più i file.
