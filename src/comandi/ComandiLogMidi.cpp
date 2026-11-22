#include "ComandiLogMidi.h"
#include "Aiuti.h"

#include <map>

// Il Monitor MIDI è un plugin a parte, in un'altra DLL: i messaggi arrivano qui solo attraverso il file che scrive, una riga
// JSON per messaggio. Il numero del file sta nel parametro «Log» del plugin, che l'host vede ma non automatizza.
namespace
{
    const juce::String nomeMonitor ("Monitor MIDI");

    juce::File cartellaLog()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Essenza").getChildFile ("Log MIDI");
    }

    // Il file del monitor sulla traccia (il primo, se ce n'è più d'uno).
    juce::File fileDellaTraccia (te::AudioTrack& t)
    {
        for (auto* p : t.pluginList)
        {
            auto* e = dynamic_cast<te::ExternalPlugin*> (p);
            if (e == nullptr || ! e->getName().containsIgnoreCase (nomeMonitor))
                continue;

            auto* istanza = e->getAudioPluginInstance();
            if (istanza == nullptr)
                throw ErroreComando ("il Monitor MIDI di '" + utf8 (t.getName()) + "' non è caricato");

            for (auto* parametro : istanza->getParameters())
                if (parametro->getName (32) == "Log")
                {
                    auto numero = parametro->getCurrentValueAsText().getIntValue();
                    return cartellaLog().getChildFile ("corrente-" + juce::String (numero) + ".jsonl");
                }

            throw ErroreComando ("il Monitor MIDI di '" + utf8 (t.getName()) + "' non dice il numero del suo log");
        }

        throw ErroreComando ("su '" + utf8 (t.getName()) + "' non c'è Essenza Monitor MIDI: inseriscilo con plugin_inserisci");
    }

    // Senza traccia né file: il log corrente scritto per ultimo.
    juce::File fileRecente()
    {
        juce::File migliore;
        for (auto& f : cartellaLog().findChildFiles (juce::File::findFiles, false, "corrente-*.jsonl"))
            if (! f.getFileName().endsWith (".1.jsonl")
                 && (migliore == juce::File() || f.getLastModificationTime() > migliore.getLastModificationTime()))
                migliore = f;

        if (migliore == juce::File())
            throw ErroreComando ("nessun log in " + utf8 (cartellaLog().getFullPathName())
                                 + ": inserisci Essenza Monitor MIDI su una traccia e fai passare del MIDI");
        return migliore;
    }

    // Le righe del file, con quelle ruotate in .1.jsonl prima.
    std::vector<json> leggiRighe (const juce::File& file)
    {
        std::vector<json> righe;
        juce::Array<juce::File> files;

        auto ruotato = file.withFileExtension ("1.jsonl");
        if (file.getFileName().startsWith ("corrente-") && ruotato.existsAsFile())
            files.add (ruotato);
        files.add (file);

        for (auto& f : files)
        {
            juce::StringArray linee;
            linee.addLines (f.loadFileAsString());

            for (auto& l : linee)
            {
                if (l.trim().isEmpty())
                    continue;
                auto j = json::parse (l.toStdString(), nullptr, false);
                if (j.is_object())
                    righe.push_back (std::move (j));
            }
        }
        return righe;
    }

    // "note" vale per nota_on e nota_off, "aftertouch" anche per quello polifonico.
    bool tipoVoluto (const std::string& tipo, const json& filtro)
    {
        if (filtro.is_null())
            return true;

        auto voluti = filtro.is_array() ? filtro : json::array ({ filtro });
        for (auto& v : voluti)
        {
            if (! v.is_string())
                continue;
            auto s = v.get<std::string>();
            if (s == tipo || (s == "note" && (tipo == "nota_on" || tipo == "nota_off"))
                 || (s == "aftertouch" && tipo == "aftertouch_poli"))
                return true;
        }
        return false;
    }

    json riassunto (const std::vector<const json*>& righe)
    {
        std::map<std::string, int> conteggi;
        std::map<int, int> note, controlli;
        int velMin = 128, velMax = -1, notaOn = 0;
        double velSomma = 0.0;
        double primoMs = 0.0, ultimoMs = 0.0;
        double primoT = 1.0e12, ultimoT = -1.0e12;
        bool tuttiInMoto = ! righe.empty();

        for (auto* r : righe)
        {
            auto tipo = r->value ("tipo", std::string());
            ++conteggi[tipo];

            if (tipo == "nota_on")
            {
                auto v = r->value ("vel", 0);
                ++note[r->value ("nota", 0)];
                velMin = std::min (velMin, v);
                velMax = std::max (velMax, v);
                velSomma += v;
                ++notaOn;
            }
            else if (tipo == "cc")
            {
                ++controlli[r->value ("cc", 0)];
            }

            auto ms = r->value ("ms", 0.0);
            if (primoMs == 0.0)
                primoMs = ms;
            ultimoMs = ms;

            // A trasporto in moto vale il tempo del brano: un render corre più veloce dell'orologio.
            if (r->value ("moto", false) && r->contains ("t") && (*r)["t"].is_number())
            {
                auto t = (*r)["t"].get<double>();
                primoT = std::min (primoT, t);
                ultimoT = std::max (ultimoT, t);
            }
            else
            {
                tuttiInMoto = false;
            }
        }

        auto piuUsati = [] (const std::map<int, int>& m, const char* chiave, bool conNome)
        {
            std::vector<std::pair<int, int>> v (m.begin(), m.end());
            std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.second > b.second || (a.second == b.second && a.first < b.first); });

            json elenco = json::array();
            for (size_t i = 0; i < std::min<size_t> (v.size(), 10); ++i)
            {
                json j = { { chiave, v[i].first }, { "volte", v[i].second } };
                if (conNome)
                    j["nome"] = utf8 (juce::MidiMessage::getMidiNoteName (v[i].first, true, true, 4));
                elenco.push_back (j);
            }
            return elenco;
        };

        auto durata = tuttiInMoto ? ultimoT - primoT : (ultimoMs - primoMs) / 1000.0;
        json j = {
            { "messaggi", righe.size() },
            { "conteggi", conteggi },
            { "durata_s", sec (durata) },
            { "durata_da", tuttiInMoto ? "trasporto" : "orologio" },
            { "messaggi_al_secondo", durata > 0.0 ? std::round (righe.size() / durata * 10.0) / 10.0 : 0.0 },
        };

        if (notaOn > 0)
        {
            j["note_piu_usate"] = piuUsati (note, "nota", true);
            j["velocita"] = { { "min", velMin }, { "max", velMax }, { "media", std::round (velSomma / notaOn * 10.0) / 10.0 } };
            j["note_al_secondo"] = durata > 0.0 ? std::round (notaOn / durata * 10.0) / 10.0 : 0.0;
        }

        if (! controlli.empty())
            j["cc_piu_usati"] = piuUsati (controlli, "cc", false);

        return j;
    }
}

void registraComandiLogMidi (Registro& r, Sessione& s)
{
    r.aggiungi ({
        "midi_log",
        "Legge il log di Essenza Monitor MIDI, il plugin che registra il MIDI che passa su una traccia (va messo prima dello "
        "strumento). Con 'traccia' legge il monitor di quella traccia, con 'file' un log qualsiasi (.jsonl), senza nessuno dei due "
        "il log scritto per ultimo. Dà un riassunto (conteggi per tipo, note e CC più usati, velocità min/max/media, messaggi al "
        "secondo) e gli ultimi messaggi, una riga ciascuno: n, ora, ms, t (secondi del trasporto), bb (battuta:battito), moto "
        "(trasporto in moto), tipo, ch, nota/nome/vel, cc/val, val (pitch bend da -8192 a 8191), dati in esadecimale, testo. "
        "I filtri valgono per entrambi. I filtri di cattura (tipi, canale, note, clock spento di norma) sono parametri del "
        "plugin: plugin_parametri e plugin_imposta.",
        schema ({ { "traccia", "", "Numero (da 1), nome o \"selezionata\": la traccia con il Monitor MIDI", false,
                    { { "type", { "integer", "string" } } } },
                  { "file", "string", "Percorso assoluto di un log .jsonl" },
                  { "ultimi", "integer", "Quanti messaggi riportare, dai più recenti (di norma 50; 0 = solo il riassunto)" },
                  { "tipo", "", "Un tipo o un elenco: nota_on, nota_off, note (entrambi), cc, pitch_bend, aftertouch, "
                                "aftertouch_poli, program_change, sysex, clock, start, stop, continue, active_sensing, sistema",
                    false, { { "type", { "string", "array" } } } },
                  { "canale", "integer", "Solo questo canale (1-16)" },
                  { "da", "number", "Solo da questo tempo del trasporto, in secondi" },
                  { "a", "number", "Solo fino a questo tempo del trasporto, in secondi" } }),
        false,
        [&s] (const json& a) -> json
        {
            juce::File file;
            if (a.contains ("file"))
                file = percorso (a, "file");
            else if (a.contains ("traccia"))
                file = fileDellaTraccia (trovaTraccia (s, a["traccia"]));
            else
                file = fileRecente();

            auto righe = leggiRighe (file);
            if (righe.empty() && ! file.existsAsFile())
                throw ErroreComando ("il log " + utf8 (file.getFullPathName())
                                     + " non c'è ancora: il monitor lo crea al primo messaggio che cattura");

            auto canale = a.value ("canale", 0);
            auto filtroTipo = a.contains ("tipo") ? a["tipo"] : json();
            auto haDa = a.contains ("da"), haA = a.contains ("a");
            auto da = a.value ("da", 0.0), finoA = a.value ("a", 0.0);

            std::vector<const json*> scelte;
            for (auto& riga : righe)
            {
                if (! tipoVoluto (riga.value ("tipo", std::string()), filtroTipo))
                    continue;
                if (canale > 0 && riga.value ("ch", 0) != canale)
                    continue;
                if (haDa || haA)
                {
                    if (! riga.contains ("t") || ! riga["t"].is_number())
                        continue;
                    auto t = riga["t"].get<double>();
                    if ((haDa && t < da) || (haA && t > finoA))
                        continue;
                }
                scelte.push_back (&riga);
            }

            auto ultimi = std::max (0, a.value ("ultimi", 50));
            json messaggi = json::array();
            for (auto i = scelte.size() > (size_t) ultimi ? scelte.size() - (size_t) ultimi : 0; i < scelte.size(); ++i)
                messaggi.push_back (*scelte[i]);

            return {
                { "file", utf8 (file.getFullPathName()) },
                { "righe_nel_file", righe.size() },
                { "riassunto", riassunto (scelte) },
                { "messaggi", messaggi },
            };
        } });
}
