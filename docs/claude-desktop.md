# Essenza con Claude Desktop

Con Claude Desktop puoi comandare Essenza scrivendo in italiano, come se avessi un tecnico del suono
accanto: «crea un progetto dagli stem nella cartella Musica\Brano», «metti un compressore sul basso»,
«il ritornello è troppo forte?». Claude usa gli stessi comandi dell'interfaccia, e tu vedi tutto
succedere nella finestra di Essenza.

Funziona con l'**account gratuito** di Claude: il piano gratuito ha un limite di messaggi al giorno, che
per lavorare su un brano di solito basta. Con un piano a pagamento i limiti sono più larghi.

## Come funziona, in breve

```
 Tu ──scrivi──▶ Claude Desktop ──▶ essenza-mcp.exe ──▶ Essenza Base (http://127.0.0.1:7777/mcp)
                     ▲                                        │
                     └──────────── risposta ◀─────────────────┘
```

- **Essenza** ha dentro un piccolo server **MCP** (Model Context Protocol, il modo standard con cui le AI usano
  i programmi). Ascolta solo sul tuo PC: nessuno da fuori può comandarla.
- **essenza-mcp.exe** è il ponte: Claude Desktop lo avvia, e lui passa i messaggi a Essenza.
  Se Essenza è chiusa, la apre.
- Claude vede l'elenco dei comandi di Essenza (sono una sessantina) con la descrizione di ognuno, e sceglie lui quali usare.

## 1. Installare Claude Desktop

1. Scarica Claude Desktop da **https://claude.ai/download** (versione per Windows) e installalo.
2. Aprilo e accedi con il tuo account (o creane uno gratuito: basta un'email).

## 2. Collegare Essenza

### Il modo facile

Se hai installato Claude Desktop **prima** di Essenza Base, nell'installer di Essenza spunta
**Collega a Claude Desktop** e hai finito.

Altrimenti, dopo aver installato Claude Desktop:

1. Apri il menu Start e cerca **Collega Essenza a Claude Desktop** (lo mette l'installer di Essenza).
2. Si apre una finestra nera che scrive «Aggiornato: ...» e «Fatto». Premi un tasto per chiuderla.
3. **Chiudi del tutto Claude Desktop**: non basta la X della finestra, perché resta aperto vicino all'orologio.
   Clic destro sull'icona di Claude vicino all'orologio → **Esci** (o *Quit*).
4. Riapri Claude Desktop.

### A mano (se il modo facile non va)

1. In Claude Desktop: menu (le tre righe in alto a sinistra) → **File** → **Impostazioni** (*Settings*)
   → **Sviluppatore** (*Developer*) → **Modifica configurazione** (*Edit Config*).
   Si apre una cartella con il file `claude_desktop_config.json`.
2. Apri il file con il Blocco note.
   - Se è vuoto, o contiene solo `{}`, sostituisci tutto con:

     ```json
     {
       "mcpServers": {
         "essenza": {
           "command": "C:\\Program Files\\Essenza Base\\essenza-mcp.exe",
           "args": []
         }
       }
     }
     ```

   - Se c'è già una sezione `"mcpServers"`, aggiungi dentro solo il blocco `"essenza": { ... }`, separato
     dagli altri con una virgola.
   - Attenzione alle **barre doppie** `\\` nel percorso: nel JSON una barra sola non vale.
3. Salva, chiudi del tutto Claude Desktop (come sopra) e riaprilo.

## 3. Controllare che funzioni

1. In Claude Desktop, nella casella dove scrivi, cerca l'icona degli **strumenti** (un cursore o un martello,
   a seconda della versione): cliccandola deve comparire **essenza** con i suoi comandi.
2. Scrivi: **«Che progetto è aperto in Essenza?»**
3. La prima volta Claude chiede il permesso di usare lo strumento `stato`: scegli
   **Consenti sempre** (*Always allow*). Lo chiederà per ogni comando nuovo: anche lì «Consenti sempre»,
   oppure «Consenti una volta» se vuoi controllare tu ogni passo.
4. Se Essenza era chiusa, si apre da sola (ci vogliono una decina di secondi). Claude risponde con il nome del
   progetto e le tracce.

## 4. Insegnare a Claude come si lavora (consigliato)

Claude conosce già i comandi, ma lavora meglio se sa anche *come* li si usa: per esempio che prima di
cancellare deve chiedere, o che gli stem di Suno si importano con un comando solo. Per questo c'è una
**skill**, cioè un foglio di istruzioni che Claude legge quando serve: `ai\skill\essenza-base\SKILL.md`
nella cartella di Essenza (`C:\Program Files\Essenza Base\ai\skill`).

### Con le Skill di Claude Desktop

1. Comprimi la cartella `essenza-base` (quella che contiene `SKILL.md`) in un file ZIP: clic destro
   → **Invia a** → **Cartella compressa**. Nell'installazione c'è già pronto `essenza-base.zip`.
2. In Claude Desktop: **Impostazioni** → **Funzionalità** (*Capabilities*) → **Skills** → **Carica skill**
   (*Upload skill*) e scegli lo ZIP.
3. Accendi l'interruttore accanto a *essenza-base*.

Le Skill possono non essere disponibili su tutti i piani o in tutte le versioni. Se non le trovi, usa il
metodo qui sotto.

### Con le preferenze personali (vale per ogni piano)

In **Impostazioni** → **Profilo** (*Profile*) c'è un riquadro di istruzioni che Claude legge in ogni chat.
Incolla questo testo:

```text
Quando parlo di musica, brani, tracce o plugin, uso Essenza Base tramite gli strumenti "essenza".
Parti sempre da 'stato'. Prima di cancellare tracce o clip, sovrascrivere file o scartare un progetto
chiedimi conferma. Per gli stem di Suno usa 'progetto_da_cartella' con il solo percorso. Non puoi ascoltare:
misura con 'livelli' e 'analizza' e poi chiedimi cosa sento. Rispondi in italiano, con parole da musicista.
```

### Con un Progetto

Se usi i **Progetti** di Claude, creane uno chiamato «Essenza», incolla il contenuto di `SKILL.md` nelle
**istruzioni del progetto** e apri lì le chat di lavoro.

## 5. Lavorare bene con Claude

- **Essenza va lasciata aperta** mentre lavori: Claude la comanda, tu guardi e ascolti.
- **Una cosa alla volta, all'inizio.** «Metti un EQ sulla voce» funziona meglio di dieci richieste in una
  frase. Quando prendi confidenza puoi chiedere lavori interi («prepara il mix del brano»).
- **Claude non sente.** Misura il volume e le frequenze, ma il giudizio finale è tuo: digli cosa senti
  («la voce è troppo indietro», «il basso rimbomba») e lui regola.
- **Tutto si annulla.** Ogni cosa che fa Claude è un passo di annulla: Ctrl+Z in Essenza, oppure
  «annulla l'ultima cosa».
- **Salva tu, o chiediglielo.** Claude salva quando glielo dici («salva il progetto»).
- **Usa i nomi delle tracce o i numeri** come li vedi: «la traccia 3», «la voce», «il master».
- **Percorsi completi** per i file: `C:\Users\Nome\Music\Brano`, non «la cartella del brano». Un trucco:
  in Esplora risorse, Maiusc + clic destro sulla cartella → **Copia come percorso**, e incolla.
- **Se una chat diventa lunghissima**, aprine una nuova: Claude dimentica i dettagli vecchi, e una chat
  nuova consuma meno il limite giornaliero. Il progetto resta in Essenza, non nella chat.

Esempi pronti: [Esempi di prompt](esempi-prompt.md). Per Suno: [Essenza e Suno](suno.md).

## Problemi frequenti

| Cosa succede | Cosa fare |
|---|---|
| Non vedo «essenza» tra gli strumenti | Chiudi davvero Claude Desktop (icona vicino all'orologio → Esci) e riaprilo. Controlla il file di configurazione (barre doppie, virgole) |
| «Essenza Base non è aperta e non sono riuscito ad aprirla» | Apri Essenza a mano e riprova. Se l'avevi spostata, il percorso nel file di configurazione deve puntare al nuovo `essenza-mcp.exe` |
| Claude dice di non avere strumenti per una DAW | Scrivigli «usa gli strumenti di essenza». Se non li vede, vedi la prima riga |
| Un comando dura tanto | Caricare un plugin pesante o analizzare un brano lungo richiede anche un minuto: aspetta, Essenza intanto è ferma |
| Ho finito i messaggi gratuiti | Il limite si azzera dopo qualche ora. Intanto Essenza si usa benissimo col mouse |
| Due Essenza aperte | Ne basta una: chiudi l'altra. Il server MCP lo tiene solo la prima |

Il registro del ponte, se serve capire un problema: in Claude Desktop, **Impostazioni → Sviluppatore**,
alla voce *essenza* → **Apri registri** (*Open logs*).

## E le altre AI?

Essenza parla MCP, che è uno standard: in teoria qualsiasi AI con il supporto MCP la può comandare,
puntandola all'indirizzo `http://127.0.0.1:7777/mcp` (Streamable HTTP) oppure al programma
`essenza-mcp.exe` (stdio). In pratica ogni servizio decide quali piani possono collegare un server sul tuo
PC, e cambia spesso le regole: a novembre 2026, ChatGPT e Gemini non lo permettono con l'account gratuito.
Se usi un'altra AI, cerca nella sua documentazione «MCP server locale» per il tuo piano. I due indirizzi sopra
sono tutto ciò che le serve sapere di Essenza.
