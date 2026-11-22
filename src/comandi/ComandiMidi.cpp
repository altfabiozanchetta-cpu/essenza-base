#include "ComandiMidi.h"
#include "Aiuti.h"
#include "../midi/MappeMidi.h"

namespace
{
    const json rifNumeroONome = { { "type", { "integer", "string" } } };

    te::MidiClip& trovaClipMidi (te::AudioTrack& t, const json& rif)
    {
        auto& clip = trovaClip (t, rif);
        auto* midi = dynamic_cast<te::MidiClip*> (&clip);

        if (midi == nullptr)
            throw ErroreComando ("'" + utf8 (clip.getName()) + "' non è una clip MIDI");

        return *midi;
    }

    te::MidiClip& clipDaArgomenti (Sessione& s, const json& a)
    {
        return trovaClipMidi (trovaTraccia (s, a["traccia"]), a["clip"]);
    }

    double battiti (te::BeatPosition b)    { return std::round (b.inBeats() * 10000.0) / 10000.0; }
    double battiti (te::BeatDuration b)    { return std::round (b.inBeats() * 10000.0) / 10000.0; }

    json noteDellaClip (te::MidiClip& clip)
    {
        json note = json::array();

        for (auto* n : clip.getSequence().getNotes())
            note.push_back ({ { "nota", n->getNoteNumber() },
                              { "nome", utf8 (juce::MidiMessage::getMidiNoteName (n->getNoteNumber(), true, true, 4)) },
                              { "inizio", battiti (n->getStartBeat()) },
                              { "durata", battiti (n->getLengthBeats()) },
                              { "velocita", n->getVelocity() } });

        return note;
    }

    // Da "1/16" o "1/8t" alla durata in battiti (un battito = un quarto).
    double grigliaInBattiti (const std::string& testo)
    {
        auto g = daUtf8 (testo).trim().toLowerCase();
        auto terzina = g.endsWithChar ('t');
        if (terzina)
            g = g.dropLastCharacters (1);

        if (g.startsWith ("1/"))
        {
            auto d = g.fromFirstOccurrenceOf ("/", false, false);
            if (d.containsOnly ("0123456789") && (d == "1" || d == "2" || d == "4" || d == "8" || d == "16" || d == "32" || d == "64"))
                return (4.0 / d.getIntValue()) * (terzina ? 2.0 / 3.0 : 1.0);
        }

        throw ErroreComando ("griglia non valida: '" + testo + "' (1/1, 1/2, 1/4, 1/8, 1/16, 1/32, 1/64, anche terzine: 1/8t)");
    }
}

void registraComandiMidi (Registro& r, Sessione& s, MappeMidi& mappe)
{
    r.aggiungi ({
        "traccia_seleziona",
        "Sceglie la traccia selezionata: riceve le note delle tastiere MIDI e si può indicare negli altri comandi con "
        "\"selezionata\". Con 'direzione' si sposta di una traccia (utile da pedale).",
        schema ({ { "traccia", "", "Numero (da 1) o nome della traccia", false, rifNumeroONome },
                  { "direzione", "string", "su oppure giu", false, { { "enum", { "su", "giu" } } } } }),
        true,
        [&s] (const json& a)
        {
            auto tracce = te::getAudioTracks (s.edit());

            if (a.contains ("traccia") == a.contains ("direzione"))
                throw ErroreComando ("indica 'traccia' oppure 'direzione'");

            if (a.contains ("traccia"))
            {
                s.seleziona (trovaTraccia (s, a["traccia"]));
            }
            else
            {
                auto direzione = a["direzione"].get<std::string>();
                if (direzione != "su" && direzione != "giu")
                    throw ErroreComando ("'direzione' deve essere su oppure giu");

                auto attuale = tracce.indexOf (s.selezionata());
                auto nuova = juce::jlimit (0, tracce.size() - 1, attuale + (direzione == "giu" ? 1 : -1));
                s.seleziona (*tracce[nuova]);
            }

            return json { { "numero", tracce.indexOf (s.selezionata()) + 1 }, { "nome", utf8 (s.selezionata()->getName()) } };
        }
    });

    r.aggiungi ({
        "midi_clip_crea",
        "Crea una clip MIDI vuota su una traccia. Poi scrivi le note con midi_note_scrivi.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "nome", "string", "Nome della clip (facoltativo)" },
                  { "posizione_s", "number", "Inizio della clip in secondi (predefinito 0)", false, { { "minimum", 0 } } },
                  { "battute", "number", "Durata in battute (predefinito 4)", false, { { "exclusiveMinimum", 0 } } } }),
        false,
        [&s] (const json& a)
        {
            auto& edit = s.edit();
            auto& t = trovaTraccia (s, a["traccia"]);
            auto posizione = a.value ("posizione_s", 0.0);
            auto battute = a.value ("battute", 4.0);

            if (posizione < 0.0)  throw ErroreComando ("'posizione_s' non può essere negativa");
            if (battute <= 0.0)   throw ErroreComando ("'battute' deve essere maggiore di 0");

            richiediTipo (t, "midi");

            auto& ts = edit.tempoSequence;
            auto inizio = te::TimePosition::fromSeconds (posizione);
            auto numeratore = ts.getTimeSig (0)->numerator.get();
            auto fine = ts.toTime (ts.toBeats (inizio) + te::BeatDuration::fromBeats (battute * numeratore));
            auto nome = daUtf8 (a.value ("nome", std::string())).trim();

            auto clip = t.insertMIDIClip (nome.isNotEmpty() ? nome : t.getName(), { inizio, fine }, nullptr);
            if (clip == nullptr)
                throw ErroreComando ("impossibile creare la clip");

            return json { { "traccia", te::getAudioTracks (edit).indexOf (&t) + 1 },
                          { "clip", t.getClips().indexOf (clip.get()) + 1 },
                          { "nome", utf8 (clip->getName()) },
                          { "inizio_s", sec (clip->getPosition().getStart().inSeconds()) },
                          { "durata_s", sec (clip->getPosition().getLength().inSeconds()) },
                          { "battiti", clip->getLengthInBeats().inBeats() } };
        }
    });

    r.aggiungi ({
        "midi_note_scrivi",
        "Scrive note in una clip MIDI. nota: 0-127 (60 = Do centrale, C4). inizio e durata in battiti dall'inizio della "
        "clip (in 4/4 un battito è un quarto). Si aggiungono a quelle esistenti, salvo 'sostituisci'.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome },
                  { "note", "array", "Elenco di {nota, inizio, durata, velocita}; velocita 1-127, predefinita 100", true,
                    { { "items", { { "type", "object" },
                                   { "properties", { { "nota", { { "type", "integer" }, { "minimum", 0 }, { "maximum", 127 } } },
                                                     { "inizio", { { "type", "number" }, { "minimum", 0 } } },
                                                     { "durata", { { "type", "number" }, { "exclusiveMinimum", 0 } } },
                                                     { "velocita", { { "type", "integer" }, { "minimum", 1 }, { "maximum", 127 } } } } },
                                   { "required", { "nota", "inizio", "durata" } } } } } },
                  { "sostituisci", "boolean", "Cancella prima le note esistenti (predefinito: false)" } }),
        false,
        [&s] (const json& a)
        {
            auto& clip = clipDaArgomenti (s, a);
            auto* annulla = &s.edit().getUndoManager();
            auto& sequenza = clip.getSequence();

            // Prima si controlla tutto: una nota sbagliata non lascia la clip scritta a metà.
            for (auto& n : a["note"])
            {
                if (! n.is_object() || ! n.contains ("nota") || ! n.contains ("inizio") || ! n.contains ("durata"))
                    throw ErroreComando ("ogni nota vuole almeno nota, inizio e durata");

                auto nota = n["nota"].get<int>();
                auto velocita = n.value ("velocita", 100);

                if (nota < 0 || nota > 127)                throw ErroreComando ("nota fuori dall'intervallo 0-127: " + std::to_string (nota));
                if (velocita < 1 || velocita > 127)        throw ErroreComando ("velocita fuori dall'intervallo 1-127: " + std::to_string (velocita));
                if (n["inizio"].get<double>() < 0.0)       throw ErroreComando ("'inizio' non può essere negativo");
                if (n["durata"].get<double>() <= 0.0)      throw ErroreComando ("'durata' deve essere maggiore di 0");
            }

            if (a.value ("sostituisci", false))
                sequenza.removeAllNotes (annulla);

            auto lunghezza = clip.getLengthInBeats().inBeats();
            int fuoriClip = 0;

            for (auto& n : a["note"])
            {
                auto inizio = n["inizio"].get<double>();
                sequenza.addNote (n["nota"].get<int>(), te::BeatPosition::fromBeats (inizio),
                                  te::BeatDuration::fromBeats (n["durata"].get<double>()),
                                  n.value ("velocita", 100), 0, annulla);

                if (inizio >= lunghezza)
                    ++fuoriClip;
            }

            json risultato = { { "note_nella_clip", sequenza.getNumNotes() }, { "battiti_clip", lunghezza } };
            if (fuoriClip > 0)
                risultato["avviso"] = "note che iniziano dopo la fine della clip e non si sentiranno: " + std::to_string (fuoriClip);

            return risultato;
        }
    });

    r.aggiungi ({
        "midi_note_leggi",
        "Legge le note di una clip MIDI: nota, nome, inizio e durata in battiti, velocità.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome } }),
        false,
        [&s] (const json& a)
        {
            auto& clip = clipDaArgomenti (s, a);
            return json { { "clip", utf8 (clip.getName()) }, { "battiti_clip", clip.getLengthInBeats().inBeats() }, { "note", noteDellaClip (clip) } };
        }
    });

    r.aggiungi ({
        "midi_quantizza",
        "Sposta l'inizio delle note di una clip verso la griglia; le durate non cambiano. Non si può annullare da qui: "
        "'forza' sotto 1 avvicina senza allineare del tutto.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome },
                  { "griglia", "string", "1/1, 1/2, 1/4, 1/8, 1/16, 1/32, 1/64; con t per le terzine (1/8t)", true },
                  { "forza", "number", "Da 0 a 1 (predefinito 1: allineamento completo)", false, { { "minimum", 0 }, { "maximum", 1 } } } }),
        false,
        [&s] (const json& a)
        {
            auto& clip = clipDaArgomenti (s, a);
            auto griglia = grigliaInBattiti (a["griglia"].get<std::string>());
            auto forza = a.value ("forza", 1.0);

            if (forza < 0.0 || forza > 1.0)
                throw ErroreComando ("'forza' deve essere compresa tra 0 e 1");

            auto* annulla = &s.edit().getUndoManager();
            int spostate = 0;

            for (auto* n : clip.getSequence().getNotes())
            {
                auto inizio = n->getStartBeat().inBeats();
                auto bersaglio = std::round (inizio / griglia) * griglia;
                auto nuovo = inizio + (bersaglio - inizio) * forza;

                if (std::abs (nuovo - inizio) > 1.0e-6)
                {
                    n->setStartAndLength (te::BeatPosition::fromBeats (nuovo), n->getLengthBeats(), annulla);
                    ++spostate;
                }
            }

            return json { { "note_spostate", spostate }, { "note", noteDellaClip (clip) } };
        }
    });

    r.aggiungi ({
        "midi_dispositivi",
        "Elenca le porte MIDI collegate: per ogni ingresso dice se è una tastiera (le note vanno alla traccia selezionata), "
        "se ha una mappa e l'ultimo messaggio ricevuto.",
        schema ({}),
        false,
        [&mappe] (const json&) { return mappe.dispositivi(); }
    });

    r.aggiungi ({
        "midi_clock",
        "Manda o no il MIDI Clock del progetto su una porta di uscita, così arpeggiatori e LED di quel dispositivo seguono il tempo. "
        "Il clock corre solo a trasporto in moto, con Start e Stop. Vale per tutti i progetti. Una porta che Essenza usa per i LED non "
        "può portarlo: si usa la seconda porta del dispositivo. Lo stato è in midi_dispositivi, voce uscite.",
        schema ({ { "porta", "string", "Nome esatto della porta di uscita", true },
                  { "attivo", "boolean", "true per mandarlo, false per smettere", true } }),
        false,
        [&s] (const json& a)
        {
            auto nome = daUtf8 (a["porta"].get<std::string>());
            auto& dm = s.engine.getDeviceManager();

            if (s.edit().getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
            {
                auto* d = dm.getMidiOutDevice (i);

                if (d == nullptr || d->getName() != nome)
                    continue;

                if (! d->isEnabled())
                    throw ErroreComando ("la porta '" + utf8 (nome) + "' la usa Essenza per i LED: il motore non può mandarci il clock. "
                                         "Prova la seconda porta del dispositivo (MIDIOUT2)");

                d->setSendingClock (a["attivo"].get<bool>());
                s.edit().restartPlayback();   // la porta entra nel grafo di riproduzione solo quando questo si ricostruisce

                return json { { "porta", utf8 (nome) }, { "clock", d->isSendingClock() } };
            }

            throw ErroreComando ("porta di uscita sconosciuta: " + utf8 (nome));
        }
    });

    r.aggiungi ({
        "mappa_elenca",
        "Mostra le mappe MIDI -> comandi (una per dispositivo, file JSON in Documenti\\Essenza\\Mappe), gli errori di caricamento, "
        "l'ultimo comando fallito da un controllo e se mappa_impara è in ascolto. Rilegge i file dal disco.",
        schema ({}),
        false,
        [&mappe] (const json&)
        {
            mappe.carica();
            return mappe.elenco();
        }
    });

    r.aggiungi ({
        "mappa_imposta",
        "Scrive la mappa completa di un dispositivo. Campi: dispositivo (nome esatto della porta), tastiera (le sue note "
        "suonano anche la traccia selezionata), regole, ritorno. Regola: {tipo: nota|cc|programma, numero, canale?, comando, "
        "argomenti}. Negli argomenti \"$valore\" diventa il valore del controllo da 0 a 1; senza \"$valore\" il comando parte "
        "solo alla pressione. Ritorno (LED): {quando: puntatore JSON in 'stato' come /trasporto/in_riproduzione, tipo: nota|cc, "
        "numero, canale?, acceso?, spento?}. Saluto all'avvio, facoltativo: avvio {disegno: 8 righe di 8 caratteri con '.' per i "
        "pad spenti, secondi, canale?, colore, colore_problema}. Si possono usare solo i comandi con il flag MIDI.",
        schema ({ { "mappa", "object", "La mappa completa", true } }),
        false,
        [&mappe] (const json& a) { return mappe.imposta (a["mappa"]); }
    });

    r.aggiungi ({
        "mappa_impara",
        "Il prossimo controllo mosso o premuto su qualunque dispositivo MIDI verrà associato a questo comando, e la mappa "
        "salvata. Risponde subito; controlla il risultato con mappa_elenca.",
        schema ({ { "comando", "string", "Il comando da associare (deve avere il flag MIDI)" },
                  { "argomenti", "object", "I suoi argomenti; \"$valore\" diventa il valore del controllo da 0 a 1" },
                  { "annulla", "boolean", "true per smettere di ascoltare" } }),
        false,
        [&mappe] (const json& a)
        {
            if (a.value ("annulla", false))
            {
                mappe.annullaImpara();
                return mappe.elenco();
            }

            if (! a.contains ("comando"))
                throw ErroreComando ("indica 'comando', oppure 'annulla'");

            mappe.impara (a["comando"].get<std::string>(), a.value ("argomenti", json::object()));
            return json { { "in_ascolto", true }, { "comando", a["comando"] } };
        }
    });
}
