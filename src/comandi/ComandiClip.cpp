#include "ComandiClip.h"
#include "Aiuti.h"

namespace
{
    const json rifNumeroONome = { { "type", { "integer", "string" } } };

    json statoClip (te::AudioTrack& t, te::Clip& c)
    {
        return { { "traccia", utf8 (t.getName()) },
                 { "clip", t.getClips().indexOf (&c) + 1 },
                 { "nome", utf8 (c.getName()) },
                 { "inizio_s", sec (c.getPosition().getStart().inSeconds()) },
                 { "durata_s", sec (c.getPosition().getLength().inSeconds()) } };
    }

    double tempo (const json& a, const char* nome)
    {
        auto valore = a[nome].get<double>();

        if (valore < 0.0)
            throw ErroreComando (std::string ("'") + nome + "' non può essere negativo");

        return valore;
    }
}

void registraComandiClip (Registro& r, Sessione& s)
{
    r.aggiungi ({
        "clip_sposta",
        "Sposta una clip nel tempo e/o su un'altra traccia, senza cambiarne la durata. "
        "Una clip audio va solo su tracce audio o vuote, una MIDI solo su tracce MIDI o vuote.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome },
                  { "posizione_s", "number", "Nuovo inizio in secondi", false, { { "minimum", 0 } } },
                  { "traccia_destinazione", "", "Traccia su cui portarla", false, rifNumeroONome } }),
        false,
        [&s] (const json& a)
        {
            auto& traccia = trovaTraccia (s, a["traccia"]);
            auto& clip = trovaClip (traccia, a["clip"]);

            if (! a.contains ("posizione_s") && ! a.contains ("traccia_destinazione"))
                throw ErroreComando ("indica 'posizione_s' e/o 'traccia_destinazione'");

            auto* destinazione = a.contains ("traccia_destinazione") ? &trovaTraccia (s, a["traccia_destinazione"]) : &traccia;
            auto posizione = a.contains ("posizione_s") ? tempo (a, "posizione_s") : -1.0;

            // Prima di toccare la clip: se la traccia la rifiuta, non deve muoversi neanche nel tempo.
            if (destinazione != &traccia)
                richiediTipo (*destinazione, tipoClip (clip));

            if (posizione >= 0.0)
                clip.setStart (te::TimePosition::fromSeconds (posizione), false, true);

            if (destinazione != &traccia && ! clip.moveTo (*destinazione))
                throw ErroreComando ("la clip non può andare sulla traccia '" + utf8 (destinazione->getName()) + "'");

            return statoClip (*destinazione, clip);
        }
    });

    r.aggiungi ({
        "clip_ridimensiona",
        "Cambia l'inizio e/o la fine di una clip: quello che resta fuori non si sente più, ma non viene cancellato.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome },
                  { "inizio_s", "number", "Nuovo inizio in secondi", false, { { "minimum", 0 } } },
                  { "fine_s", "number", "Nuova fine in secondi", false, { { "minimum", 0 } } } }),
        false,
        [&s] (const json& a)
        {
            auto& traccia = trovaTraccia (s, a["traccia"]);
            auto& clip = trovaClip (traccia, a["clip"]);
            auto posizione = clip.getPosition();

            if (! a.contains ("inizio_s") && ! a.contains ("fine_s"))
                throw ErroreComando ("indica 'inizio_s' e/o 'fine_s'");

            auto inizio = a.contains ("inizio_s") ? tempo (a, "inizio_s") : posizione.getStart().inSeconds();
            auto fine = a.contains ("fine_s") ? tempo (a, "fine_s") : posizione.getEnd().inSeconds();

            if (fine <= inizio)
                throw ErroreComando ("la fine deve venire dopo l'inizio");

            if (a.contains ("fine_s"))
                clip.setEnd (te::TimePosition::fromSeconds (fine), true);

            if (a.contains ("inizio_s"))
                clip.setStart (te::TimePosition::fromSeconds (inizio), true, false);

            return statoClip (traccia, clip);
        }
    });

    r.aggiungi ({
        "clip_taglia",
        "Taglia una clip in due in un punto. Senza 'posizione_s' taglia alla posizione del trasporto.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome },
                  { "posizione_s", "number", "Punto del taglio in secondi", false, { { "minimum", 0 } } } }),
        false,
        [&s] (const json& a)
        {
            auto& traccia = trovaTraccia (s, a["traccia"]);
            auto& clip = trovaClip (traccia, a["clip"]);
            auto punto = a.contains ("posizione_s") ? te::TimePosition::fromSeconds (tempo (a, "posizione_s"))
                                                    : s.edit().getTransport().getPosition();
            auto posizione = clip.getPosition();

            if (punto <= posizione.getStart() || punto >= posizione.getEnd())
                throw ErroreComando ("il punto del taglio deve cadere dentro la clip");

            auto* seconda = traccia.splitClip (clip, punto);
            if (seconda == nullptr)
                throw ErroreComando ("impossibile tagliare la clip");

            return json { { "prima", statoClip (traccia, clip) }, { "seconda", statoClip (traccia, *seconda) } };
        }
    });

    r.aggiungi ({
        "clip_rimuovi",
        "Elimina una clip dalla traccia (il file audio resta su disco).",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, rifNumeroONome },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", true, rifNumeroONome } }),
        false,
        [&s] (const json& a)
        {
            auto& clip = trovaClip (trovaTraccia (s, a["traccia"]), a["clip"]);
            auto nome = utf8 (clip.getName());
            clip.removeFromParent();
            return json { { "rimossa", nome } };
        }
    });

    r.aggiungi ({
        "annulla",
        "Annulla l'ultimo comando che ha cambiato il progetto.",
        schema ({}),
        true,
        [&s] (const json&)
        {
            auto& undo = s.edit().getUndoManager();
            if (! undo.canUndo())
                throw ErroreComando ("non c'è niente da annullare");

            s.edit().undo();
            return json { { "annullato", true }, { "si_puo_ripetere", undo.canRedo() } };
        }
    });

    r.aggiungi ({
        "ripeti",
        "Rifà l'ultimo comando annullato.",
        schema ({}),
        true,
        [&s] (const json&)
        {
            auto& undo = s.edit().getUndoManager();
            if (! undo.canRedo())
                throw ErroreComando ("non c'è niente da ripetere");

            s.edit().redo();
            return json { { "ripetuto", true }, { "si_puo_annullare", undo.canUndo() } };
        }
    });
}
