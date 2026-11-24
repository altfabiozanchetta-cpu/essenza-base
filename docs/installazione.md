# Installazione

Tempo: dieci minuti. Serve Windows 10 o 11 a 64 bit.

## 1. Scaricare e avviare l'installer

1. Scarica l'ultima versione di `EssenzaBase-Setup-<versione>.exe` dalla pagina [Releases](https://github.com/altfabiozanchetta-cpu/essenza-base/releases).
2. Fai doppio clic sul file.
3. Windows può mostrare la finestra blu **«Windows ha protetto il PC»**. Appare perché il programma
   non ha una firma digitale a pagamento, non perché sia pericoloso. Clicca **Ulteriori informazioni**
   e poi **Esegui comunque**.
4. Windows chiede il permesso di amministratore: rispondi **Sì**. Serve per mettere i plugin nella
   cartella comune dei VST3, dove li trovano anche le altre DAW.
5. Segui le pagine dell'installer:
   - **Cartella**: lascia quella proposta (`C:\Program Files\Essenza Base`).
   - **Collega a Claude Desktop**: spunta la casella solo se hai già installato Claude Desktop.
     Puoi farlo anche dopo, vedi [Essenza con Claude Desktop](claude-desktop.md).
   - **Icona sul desktop**: a piacere.
6. Alla fine lascia la spunta su **Avvia Essenza Base** e clicca **Fine**.

### Cosa viene installato e dove

| Cosa | Dove |
|---|---|
| Il programma (`Essenza.exe`) e il ponte per l'AI (`essenza-mcp.exe`) | `C:\Program Files\Essenza Base` |
| I nove plugin Essenza (`.vst3`) | `C:\Program Files\Common Files\VST3` |
| Progetti, impostazioni, mappe MIDI, modelli, preset | `Documenti\Essenza` (creata al primo avvio) |

Tutto ciò che crei sta in **Documenti\Essenza**: per fare un backup basta copiare quella cartella.

## 2. Il primo avvio

Al primo avvio Essenza fa da sola tre cose:

1. **Sceglie la scheda audio.** Se trova una scheda con un driver ASIO (Focusrite, Behringer,
   Steinberg, MOTU...), usa quella. Altrimenti usa l'audio normale di Windows, che va bene per
   ascoltare, mixare ed esportare.
2. **Crea `Documenti\Essenza`** con le cartelle Progetti, Impostazioni, Mappe e Modelli.
3. **Apre un progetto vuoto** chiamato «Senza titolo».

Poi conviene fare una cosa a mano, una volta sola: **cercare i plugin**.

### Cercare i plugin

Essenza deve leggere i plugin VST3 installati sul PC prima di poterli usare.

1. In basso clicca la scheda **Plugin**.
2. Se l'elenco è vuoto, clicca **Cerca plugin** (o chiedilo all'AI: «cerca i plugin»).
3. Aspetta: con pochi plugin basta un minuto, con tanti plugin di terzi anche dieci. Essenza resta usabile
   mentre cerca, e un plugin che si blocca non blocca Essenza.

I plugin Essenza (EQ, Compressore, Limiter, Riverbero, Spettro, Synth, Batteria, Campionatore, Monitor MIDI)
devono comparire tutti. Quelli di terzi compaiono solo se sono **VST3**: i vecchi VST2 (`.dll`) non sono supportati.

## 3. La scheda audio

Clicca **Audio** in alto a destra per aprire le impostazioni.

| Campo | Cosa scegliere |
|---|---|
| **Tipo** | `ASIO` se hai una scheda esterna col suo driver; altrimenti `Windows Audio` |
| **Dispositivo** | La tua scheda, o le casse/cuffie del PC |
| **Frequenza** | 48000 Hz (o 44100, se la scheda lo preferisce) |
| **Buffer** | 256 campioni per iniziare. Più basso = meno ritardo ma più rischio di scricchiolii |

### Il ritardo (latenza)

Con l'audio integrato di Windows c'è un ritardo di 20-30 millesimi di secondo tra il tasto premuto e il
suono. Per ascoltare, mixare ed esportare non conta niente. Quando suoni una tastiera MIDI dal vivo invece si sente un po'.
Se ti dà fastidio:

- abbassa il buffer (128, poi 64) finché non senti scricchiolii;
- oppure installa **ASIO4ALL** (gratuito) e sceglilo a mano come dispositivo ASIO;
- la soluzione vera è una scheda audio USB con driver ASIO: bastano quelle da 50-100 euro.

### Non sento niente

1. In **Audio** controlla che il dispositivo di uscita sia quello dove hai casse o cuffie.
2. Controlla il volume del master (la striscia a destra nel Mixer) e quello di Windows.
3. Con un driver ASIO, un altro programma aperto (un'altra DAW, un browser con un video) può tenere
   occupata la scheda: chiudilo e riavvia Essenza.
4. Se il suono è distorto o «strano» e prima non lo era, spegni e riaccendi la scheda audio esterna:
   capita che il driver si confonda.

## 4. Tastiera MIDI (facoltativa)

Collega la tastiera via USB **prima** di aprire Essenza. Non serve configurare niente: ogni tastiera
suona la traccia selezionata. Senza tastiera c'è la scheda **Tastiera** in basso, da suonare col mouse
o coi tasti del computer.

Le superfici di controllo (pulsanti e manopole) si configurano con le **mappe** in
`Documenti\Essenza\Mappe`: ce ne sono due di esempio (Akai APC mini mk2, M-Audio Oxygen Pro Mini).
Se ne fa una nuova chiedendola all'AI, che sa farlo con il comando `mappa_imposta`.

## 5. Aggiornare

Quando esce una versione nuova:

1. Chiudi Essenza.
2. Scarica il nuovo `EssenzaBase-Setup-<versione>.exe` dalla pagina
   [Releases](https://github.com/altfabiozanchetta-cpu/essenza-base/releases) e avvialo, come la prima volta.
   Non serve disinstallare: l'installer sostituisce programma e plugin al loro posto.
3. Progetti, impostazioni, mappe, modelli e preset in `Documenti\Essenza` restano come sono.
4. Apri Essenza e, se la versione porta plugin nuovi, rifai **Cerca plugin** nella scheda Plugin.

Le novità di ogni versione sono scritte nella pagina Releases.

## 6. Disinstallare

Impostazioni di Windows → App → Essenza Base → Disinstalla. La cartella `Documenti\Essenza` resta,
con i tuoi progetti: cancellala a mano se non ti serve più.

## Problemi frequenti

| Problema | Soluzione |
|---|---|
| «Windows ha protetto il PC» | Ulteriori informazioni → Esegui comunque (vedi sopra) |
| Essenza non parte, o si chiude subito | Riavvia il PC. Se si ripete, rinomina `Documenti\Essenza\Impostazioni` in `Impostazioni vecchie` e riprova: Essenza riparte da zero |
| La tastiera MIDI non suona | Seleziona una traccia che abbia uno strumento (per esempio Essenza Synth). Una tastiera collegata dopo l'avvio compare entro qualche secondo |
| Un plugin di terzi non compare | Deve essere VST3. Rifai la ricerca dei plugin |
| L'AI dice che Essenza non risponde | Essenza deve essere aperta (il ponte la apre da sé, ma la prima volta ci mette qualche secondo). Vedi [Essenza con Claude Desktop](claude-desktop.md) |
