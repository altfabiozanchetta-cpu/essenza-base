#include "ComandiTracce.h"
#include "Aiuti.h"

namespace
{
    constexpr double passo = 0.05;            // finestre da 50 ms
    constexpr double durataMinimaNota = 0.3;
    const float sogliaSuono = juce::Decibels::decibelsToGain (-50.0f);

    // Il picco di ogni finestra di un file, letto una volta sola: gli stem non cambiano, e riaprire la finestra Tracce deve essere immediato.
    struct Inviluppo
    {
        juce::Time modifica;
        std::vector<float> picchi;
    };

    const std::vector<float>& picchiDelFile (const juce::File& file)
    {
        static std::map<juce::String, Inviluppo> memoria;
        static const std::vector<float> vuoto;

        auto& voce = memoria[file.getFullPathName()];
        auto modifica = file.getLastModificationTime();

        if (voce.modifica == modifica && ! voce.picchi.empty())
            return voce.picchi;

        voce = { modifica, {} };

        juce::AudioFormatManager formati;
        formati.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> lettore (formati.createReaderFor (file));

        if (lettore == nullptr || lettore->sampleRate <= 0.0)
            return vuoto;

        auto campioni = (juce::int64) std::round (passo * lettore->sampleRate);
        auto canali = (int) juce::jmin (2u, lettore->numChannels);

        for (juce::int64 inizio = 0; inizio < lettore->lengthInSamples; inizio += campioni)
        {
            juce::Range<float> livelli[2];
            lettore->readMaxLevels (inizio, (int) juce::jmin (campioni, lettore->lengthInSamples - inizio), livelli, canali);

            auto picco = 0.0f;
            for (int c = 0; c < canali; ++c)
                picco = juce::jmax (picco, -livelli[c].getStart(), livelli[c].getEnd());

            voce.picchi.push_back (picco);
        }

        return voce.picchi;
    }

    // Segna le finestre del brano in cui la clip suona.
    void segnaClip (te::Clip& c, std::vector<char>& attive)
    {
        auto n = (int) attive.size();
        auto pos = c.getPosition();
        auto inizio = pos.getStart().inSeconds(), fine = pos.getEnd().inSeconds();

        auto segna = [&] (double da, double a)
        {
            da = juce::jmax (da, inizio);
            a = juce::jmin (a, fine);
            for (int k = juce::jmax (0, (int) (da / passo)); k < n && k * passo < a; ++k)
                attive[(size_t) k] = 1;
        };

        if (auto* a = dynamic_cast<te::AudioClipBase*> (&c))
        {
            auto& picchi = picchiDelFile (a->getAudioFile().getFile());
            auto velocita = a->getSpeedRatio() > 0.0 ? a->getSpeedRatio() : 1.0;
            auto scarto = pos.getOffset().inSeconds();

            for (int k = juce::jmax (0, (int) (inizio / passo)); k < n && k * passo < fine; ++k)
            {
                // Il centro della finestra, nel tempo del file.
                auto t = (k + 0.5) * passo;
                auto j = (int) ((scarto + (t - inizio) * velocita) / passo);

                if (j >= 0 && j < (int) picchi.size() && picchi[(size_t) j] > sogliaSuono)
                    attive[(size_t) k] = 1;
            }
        }
        else if (auto* m = dynamic_cast<te::MidiClip*> (&c))
        {
            // Ogni nota conta almeno 0,3 s, come la coda di un colpo: i colpi di batteria durano pochi millisecondi
            // e la batteria MIDI sembrerebbe quasi vuota accanto al suo audio.
            for (auto* nota : m->getSequence().getNotes())
            {
                auto da = nota->getEditStartTime (*m).inSeconds();
                segna (da, juce::jmax (nota->getEditEndTime (*m).inSeconds(), da + durataMinimaNota));
            }
        }
    }

    juce::Colour coloreDaTesto (const std::string& testo)
    {
        auto t = daUtf8 (testo).trim().toLowerCase();

        if (t == "nessuno" || t.isEmpty())
            return {};

        for (auto& v : tavolozza())
            if (t == v.nome)
                return juce::Colour (v.argb);

        if (t.startsWith ("#") && t.length() == 7 && t.substring (1).containsOnly ("0123456789abcdef"))
            return juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) t.substring (1).getHexValue32()));

        juce::StringArray nomi;
        for (auto& v : tavolozza())
            nomi.add (v.nome);

        throw ErroreComando ("colore sconosciuto: '" + testo + "'. Colori: " + utf8 (nomi.joinIntoString (", ")) + ", oppure #rrggbb o nessuno");
    }

    json voceRiempimento (const InfoTraccia& i, int numero)
    {
        return { { "numero", numero }, { "nome", utf8 (i.nome) }, { "tipo", i.tipo },
                 { "riempimento", i.riempimento < 0.0 ? json (nullptr) : json (i.riempimento) } };
    }

    // Sposta la traccia al posto 'posizione' (da 1) tra le tracce audio.
    void spostaTraccia (te::Edit& edit, te::AudioTrack& t, int posizione)
    {
        auto tracce = te::getAudioTracks (edit);
        auto attuale = tracce.indexOf (&t) + 1;

        if (posizione == attuale)
            return;

        tracce.removeFirstMatchingValue (&t);

        if (posizione > 1)
        {
            edit.moveTrack (&t, te::TrackInsertPoint (nullptr, tracce[posizione - 2]));
            return;
        }

        // In cima: il motore non ha un "prima di", quindi la si mette dopo la prima e poi la prima dopo di lei.
        auto* prima = tracce.getFirst();
        edit.moveTrack (&t, te::TrackInsertPoint (nullptr, prima));
        edit.moveTrack (prima, te::TrackInsertPoint (nullptr, &t));
    }
}

const std::vector<VoceTavolozza>& tavolozza()
{
    static const std::vector<VoceTavolozza> colori {
        { "rosso",   0xffd9604c }, { "arancio", 0xffe08a3c }, { "ambra",   0xffe0a83a }, { "giallo",  0xffd8c85a },
        { "verde",   0xff7fb069 }, { "acqua",   0xff5bb5a2 }, { "azzurro", 0xff5aa9d6 }, { "blu",     0xff6c7fd8 },
        { "viola",   0xff9a76d0 }, { "rosa",    0xffd47aa8 }, { "grigio",  0xff9a948a }, { "bianco",  0xfff0ebe0 },
    };
    return colori;
}

std::string nomeColore (juce::Colour c)
{
    if (c.getAlpha() == 0)
        return {};

    for (auto& v : tavolozza())
        if (c.getARGB() == v.argb)
            return v.nome;

    return "#" + c.toDisplayString (false).toLowerCase().toStdString();
}

std::vector<InfoTraccia> infoTracce (Sessione& s)
{
    auto& edit = s.edit();
    auto durata = edit.getLength().inSeconds();
    auto finestre = (size_t) juce::jmax (1, (int) std::ceil (durata / passo));

    std::vector<InfoTraccia> elenco;

    for (auto* t : te::getAudioTracks (edit))
    {
        InfoTraccia i { t->itemID, t->getName(), t->getColour(), tipoTraccia (*t) };
        auto clip = t->getClips();

        if (! clip.isEmpty() && durata > 0.0)
        {
            std::vector<char> attive (finestre, 0);
            for (auto* c : clip)
                segnaClip (*c, attive);

            auto piene = std::count (attive.begin(), attive.end(), (char) 1);
            i.riempimento = std::round (1000.0 * (double) piene / (double) finestre) / 10.0;
        }

        elenco.push_back (i);
    }

    return elenco;
}

void registraComandiTracce (Registro& r, Sessione& s)
{
    r.aggiungi ({
        "tracce_riempimento",
        "Quanto suona ogni traccia, in % del brano (da 0 alla fine dell'ultima clip): una traccia audio conta dove supera -50 dBFS "
        "(finestre da 50 ms), una MIDI dove ha note (ognuna conta almeno 0,3 s). Serve a trovare gli stem quasi vuoti. Le tracce senza clip (bus, vuote, "
        "strumenti senza note) hanno riempimento null. Il primo calcolo legge i file (qualche decimo di secondo a stem), poi è immediato.",
        schema ({}),
        false,
        [&s] (const json&)
        {
            json tracce = json::array();
            int n = 1;
            for (auto& i : infoTracce (s))
                tracce.push_back (voceRiempimento (i, n++));

            return json { { "durata_s", sec (s.edit().getLength().inSeconds()) }, { "tracce", tracce } };
        }
    });

    r.aggiungi ({
        "tracce_elimina_vuote",
        "Elimina le tracce che suonano meno di 'soglia' % del brano (vedi tracce_riempimento). Senza 'conferma' non tocca niente e "
        "dice soltanto quali eliminerebbe: mostrale prima all'utente, perché un colpo solo (un piatto, un effetto) può stare sotto soglia "
        "ed essere importante. Le tracce senza clip non vengono mai toccate. È un solo passo di annulla; i file degli stem restano su disco.",
        schema ({ { "soglia", "number", "Percentuale sotto cui eliminare (predefinito 5)", false, { { "minimum", 0 }, { "maximum", 100 } } },
                  { "conferma", "boolean", "true per eliminare davvero; senza, solo l'elenco" } }),
        false,
        [&s] (const json& a)
        {
            auto soglia = a.value ("soglia", 5.0);
            auto conferma = a.value ("conferma", false);
            auto info = infoTracce (s);

            json scelte = json::array();
            std::vector<te::EditItemID> daTogliere;

            for (size_t k = 0; k < info.size(); ++k)
                if (info[k].riempimento >= 0.0 && info[k].riempimento < soglia)
                {
                    scelte.push_back (voceRiempimento (info[k], (int) k + 1));
                    daTogliere.push_back (info[k].id);
                }

            if (! conferma)
                return json { { "soglia", soglia }, { "da_eliminare", scelte }, { "eliminate", false },
                              { "nota", "niente eliminato: ripeti con conferma true" } };

            for (auto& id : daTogliere)
                for (auto* t : te::getAudioTracks (s.edit()))
                    if (t->itemID == id)
                    {
                        s.edit().deleteTrack (t);
                        break;
                    }

            return json { { "soglia", soglia }, { "eliminate", scelte } };
        }
    });

    r.aggiungi ({
        "traccia_sposta",
        "Sposta una traccia a un altro posto nell'elenco: 'posizione' 1 la mette in cima, il numero delle tracce in fondo. "
        "Le altre scorrono di uno.",
        schema ({ { "traccia", "", "Numero (da 1) o nome della traccia", true, { { "type", { "integer", "string" } } } },
                  { "posizione", "integer", "Il nuovo posto, da 1", true, { { "minimum", 1 } } } }),
        false,
        [&s] (const json& a)
        {
            auto& t = trovaTraccia (s, a["traccia"]);
            auto quante = te::getAudioTracks (s.edit()).size();
            auto posizione = a["posizione"].get<int>();

            if (posizione < 1 || posizione > quante)
                throw ErroreComando ("'posizione' va da 1 a " + std::to_string (quante));

            spostaTraccia (s.edit(), t, posizione);

            json ordine = json::array();
            for (auto* x : te::getAudioTracks (s.edit()))
                ordine.push_back (utf8 (x->getName()));

            return json { { "traccia", utf8 (t.getName()) }, { "posizione", te::getAudioTracks (s.edit()).indexOf (&t) + 1 }, { "ordine", ordine } };
        }
    });

    r.aggiungi ({
        "tracce_finestra",
        "Apre (o chiude) sullo schermo dell'utente la finestra Tracce: ordine, nomi, colori e riempimento di tutte le tracce, con le spunte "
        "per eliminare quelle quasi vuote. Utile dopo progetto_da_cartella, per lasciare a lui le scelte.",
        schema ({ { "azione", "string", "apri o chiudi (predefinito: apri)", false, { { "enum", { "apri", "chiudi" } } } } }),
        true,
        [&s] (const json& a)
        {
            if (! s.finestraTracce)
                throw ErroreComando ("l'interfaccia non è aperta");

            auto apri = a.value ("azione", std::string ("apri")) != "chiudi";
            s.finestraTracce (apri);
            return json { { "finestra", apri ? "aperta" : "chiusa" } };
        }
    });

    r.aggiungi ({
        "traccia_colore",
        "Dà un colore al nome della traccia, nella timeline e nel Mixer: rosso, arancio, ambra, giallo, verde, acqua, azzurro, blu, "
        "viola, rosa, grigio, bianco, oppure #rrggbb; 'nessuno' lo toglie.",
        schema ({ { "traccia", "", "Numero (da 1) o nome della traccia", true, { { "type", { "integer", "string" } } } },
                  { "colore", "string", "Nome del colore, #rrggbb o nessuno", true } }),
        false,
        [&s] (const json& a)
        {
            auto& t = trovaTraccia (s, a["traccia"]);
            t.setColour (coloreDaTesto (a["colore"].get<std::string>()));
            auto nome = nomeColore (t.getColour());
            return json { { "traccia", utf8 (t.getName()) }, { "colore", nome.empty() ? std::string ("nessuno") : nome } };
        }
    });
}
