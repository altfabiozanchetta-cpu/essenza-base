#include "ComandiPlugin.h"
#include "Aiuti.h"
#include "../plugin/ScansionePlugin.h"

namespace
{
    const json rifTracciaOPlugin = { { "type", { "integer", "string" } } };
    const char* const dovePlugin = "Numero (da 1), nome, \"selezionata\" oppure \"master\"";

    //==============================================================================
    // Preferiti: un file JSON con i nomi, leggibile e modificabile anche a mano.
    juce::File filePreferiti()
    {
        return Sessione::cartellaImpostazioni().getChildFile ("preferiti.json");
    }

    juce::StringArray leggiPreferiti()
    {
        juce::StringArray nomi;

        auto testo = filePreferiti().loadFileAsString();
        if (testo.isEmpty())
            return nomi;

        auto dati = json::parse (testo.toStdString(), nullptr, false);
        if (dati.is_array())
            for (auto& n : dati)
                if (n.is_string())
                    nomi.add (daUtf8 (n.get<std::string>()));

        return nomi;
    }

    void scriviPreferiti (const juce::StringArray& nomi)
    {
        json dati = json::array();
        for (auto& n : nomi)
            dati.push_back (utf8 (n));

        filePreferiti().getParentDirectory().createDirectory();
        if (! filePreferiti().replaceWithText (daUtf8 (dati.dump (2))))
            throw ErroreComando ("impossibile scrivere " + utf8 (filePreferiti().getFullPathName()));
    }

    //==============================================================================
    // I plugin noti al sistema
    bool corrisponde (const juce::PluginDescription& d, const juce::String& filtro)
    {
        auto testo = d.name + " " + d.manufacturerName + " " + d.category;

        juce::StringArray parole;
        parole.addTokens (filtro, " ", "");

        for (auto& p : parole)
            if (p.isNotEmpty() && ! testo.containsIgnoreCase (p))
                return false;

        return true;
    }

    juce::Array<juce::PluginDescription> tipiNoti (Sessione& s)
    {
        auto tipi = s.engine.getPluginManager().knownPluginList.getTypes();

        if (tipi.isEmpty())
            throw ErroreComando ("nessun plugin noto: lancia prima plugin_scansiona");

        return tipi;
    }

    // Nome esatto (maiuscole a parte), oppure una parte del nome se è inconfondibile.
    juce::PluginDescription trovaDescrizione (Sessione& s, const std::string& richiesto)
    {
        auto nome = daUtf8 (richiesto).trim();
        juce::Array<juce::PluginDescription> simili;

        for (auto& d : tipiNoti (s))
        {
            if (d.name.equalsIgnoreCase (nome))
                return d;

            if (d.name.containsIgnoreCase (nome))
                simili.add (d);
        }

        if (simili.size() == 1)
            return simili[0];

        if (simili.isEmpty())
            throw ErroreComando ("nessun plugin si chiama '" + richiesto + "': cercalo con plugin_elenca");

        std::string elenco;
        for (int i = 0; i < juce::jmin (10, simili.size()); ++i)
            elenco += (i > 0 ? ", " : "") + utf8 (simili[i].name);

        throw ErroreComando ("'" + richiesto + "' corrisponde a " + std::to_string (simili.size())
                             + " plugin: " + elenco);
    }

    //==============================================================================
    // Dove stanno i plugin: la catena di una traccia o quella del master, che il motore suona prima del volume generale.
    struct Catena
    {
        te::PluginList& lista;
        juce::String nome;
        te::AudioTrack* traccia;   // nullptr per il master
    };

    Catena catenaDa (Sessione& s, const json& rif)
    {
        if (eMaster (rif))
            return { s.edit().getMasterPluginList(), "Master", nullptr };

        auto& t = trovaTraccia (s, rif);
        return { t.pluginList, t.getName(), &t };
    }

    // Volume, misuratore, invii e ritorno dei bus sono meccanica nostra e restano fuori dalla numerazione.
    juce::Array<te::Plugin*> pluginUtente (te::PluginList& lista)
    {
        juce::Array<te::Plugin*> elenco;

        for (auto* p : lista)
            if (dynamic_cast<te::VolumeAndPanPlugin*> (p) == nullptr
                 && dynamic_cast<te::LevelMeterPlugin*> (p) == nullptr
                 && dynamic_cast<te::AuxSendPlugin*> (p) == nullptr
                 && dynamic_cast<te::AuxReturnPlugin*> (p) == nullptr)
                elenco.add (p);

        return elenco;
    }

    json statoPlugin (te::Plugin& p, int numero)
    {
        json j = {
            { "numero", numero },
            { "nome", utf8 (p.getName()) },
            { "produttore", utf8 (p.getVendor()) },
            { "tipo", p.isSynth() ? "strumento" : "effetto" },
            { "attivo", p.isEnabled() },
            { "finestra_aperta", p.windowState != nullptr && p.windowState->isWindowShowing() },
        };

        if (auto* e = dynamic_cast<te::ExternalPlugin*> (&p))
            if (e->isMissing())
                j["errore"] = utf8 (e->getLoadError());

        return j;
    }

    te::Plugin& trovaPlugin (const Catena& c, const json& rif)
    {
        auto elenco = pluginUtente (c.lista);

        if (rif.is_number_integer())
        {
            auto n = rif.get<int>();
            if (n < 1 || n > elenco.size())
                throw ErroreComando ("'" + utf8 (c.nome) + "' non ha il plugin " + std::to_string (n)
                                     + " (ne ha " + std::to_string (elenco.size()) + ")");
            return *elenco[n - 1];
        }

        auto nome = daUtf8 (rif.get<std::string>()).trim();
        juce::Array<te::Plugin*> simili;

        for (auto* p : elenco)
        {
            if (p->getName().equalsIgnoreCase (nome))
                return *p;

            if (p->getName().containsIgnoreCase (nome))
                simili.add (p);
        }

        if (simili.size() == 1)
            return *simili[0];

        if (simili.isEmpty())
            throw ErroreComando ("su '" + utf8 (c.nome) + "' non c'è il plugin '" + utf8 (nome) + "'");

        throw ErroreComando ("'" + utf8 (nome) + "' corrisponde a più plugin di '" + utf8 (c.nome) + "': indica il numero");
    }

    te::Plugin& pluginDaArgomenti (Sessione& s, const json& a)
    {
        return trovaPlugin (catenaDa (s, a["traccia"]), a["plugin"]);
    }

    //==============================================================================
    // I parametri: si leggono e si scrivono da 0 a 1, come i controlli MIDI. Il testo è quello del plugin.
    json statoParametro (te::AutomatableParameter& p, int numero)
    {
        return {
            { "numero", numero },
            { "nome", utf8 (p.getParameterName()) },
            { "valore", std::round ((double) p.getCurrentNormalisedValue() * 10000.0) / 10000.0 },
            { "testo", utf8 (p.getCurrentValueAsString()) },
            { "unita", utf8 (p.getLabel()) },
        };
    }

    te::AutomatableParameter& trovaParametro (te::Plugin& plugin, const json& rif, int& numero)
    {
        auto parametri = plugin.getAutomatableParameters();

        if (rif.is_number_integer())
        {
            numero = rif.get<int>();
            if (numero < 1 || numero > parametri.size())
                throw ErroreComando ("'" + utf8 (plugin.getName()) + "' non ha il parametro " + std::to_string (numero)
                                     + " (ne ha " + std::to_string (parametri.size()) + ")");
            return *parametri[numero - 1];
        }

        auto nome = daUtf8 (rif.get<std::string>()).trim();
        int simili = 0, primoSimile = -1;

        for (int i = 0; i < parametri.size(); ++i)
        {
            auto nomeParametro = parametri[i]->getParameterName();

            if (nomeParametro.equalsIgnoreCase (nome))
            {
                numero = i + 1;
                return *parametri[i];
            }

            if (nomeParametro.containsIgnoreCase (nome) && simili++ == 0)
                primoSimile = i;
        }

        if (simili == 1)
        {
            numero = primoSimile + 1;
            return *parametri[primoSimile];
        }

        if (simili == 0)
            throw ErroreComando ("'" + utf8 (plugin.getName()) + "' non ha un parametro '" + utf8 (nome)
                                 + "': cercalo con plugin_parametri");

        throw ErroreComando ("'" + utf8 (nome) + "' corrisponde a " + std::to_string (simili)
                             + " parametri: cercali con plugin_parametri e indica il numero");
    }

    te::ExternalPlugin& pluginEsterno (te::Plugin& p)
    {
        auto* e = dynamic_cast<te::ExternalPlugin*> (&p);

        if (e == nullptr || e->getAudioPluginInstance() == nullptr)
            throw ErroreComando ("'" + utf8 (p.getName()) + "' non è caricato");

        return *e;
    }

    json statoScansione (Sessione& s, ScansionePlugin& scansione)
    {
        auto st = scansione.stato();

        json falliti = json::array();
        for (auto& f : st.falliti)
            falliti.push_back (utf8 (f));

        json j = {
            { "in_corso", st.inCorso },
            { "fatti", st.fatti },
            { "totale", st.totale },
            { "plugin_noti", s.engine.getPluginManager().knownPluginList.getNumTypes() },
            { "falliti", falliti },
        };

        if (st.corrente.isNotEmpty())
            j["corrente"] = utf8 (st.corrente);

        return j;
    }
}

namespace
{
    //==============================================================================
    // L'automazione: ogni unità nella sua misura naturale, come nel resto dei comandi.
    enum class Unita { decibel, pan, normale };

    struct Bersaglio
    {
        te::AutomatableParameter& parametro;
        Unita unita;
        std::string nome;
    };

    Bersaglio bersaglioDa (Sessione& s, const json& a)
    {
        auto catena = catenaDa (s, a["traccia"]);

        if (a.contains ("plugin"))
        {
            auto& plugin = trovaPlugin (catena, a["plugin"]);
            int numero = 0;
            auto& parametro = trovaParametro (plugin, a["parametro"], numero);
            return { parametro, Unita::normale, utf8 (plugin.getName()) + ": " + utf8 (parametro.getParameterName()) };
        }

        auto nome = a["parametro"].is_string() ? a["parametro"].get<std::string>() : std::string();
        auto* volume = catena.traccia != nullptr ? catena.traccia->getVolumePlugin() : s.edit().getMasterVolumePlugin().get();

        if (volume != nullptr && nome == "volume")   return { *volume->volParam, Unita::decibel, "volume" };
        if (volume != nullptr && nome == "pan")      return { *volume->panParam, Unita::pan, "pan" };

        if (nome == "invio")
        {
            if (catena.traccia == nullptr || ! a.contains ("bus"))
                throw ErroreComando ("per automatizzare un invio indica la traccia e 'bus'");

            auto numero = numeroBus (trovaTraccia (s, a["bus"]));

            for (auto* p : catena.lista)
                if (auto* invio = dynamic_cast<te::AuxSendPlugin*> (p); invio != nullptr && invio->getBusNumber() == numero)
                    return { *invio->gain, Unita::decibel, "invio " + utf8 (trovaTraccia (s, a["bus"]).getName()) };

            throw ErroreComando ("'" + utf8 (catena.nome) + "' non manda a quel bus: crea prima l'invio con invio_imposta");
        }

        throw ErroreComando ("senza 'plugin', 'parametro' può essere volume, pan o invio");
    }

    float versoMotore (const Bersaglio& b, double v)
    {
        auto entro = [v] (double minimo, double massimo, const char* testo)
        {
            if (v < minimo || v > massimo)
                throw ErroreComando (std::string ("valore fuori scala: ") + testo);
        };

        switch (b.unita)
        {
            case Unita::decibel:  entro (-100.0, 6.0, "da -100 a +6 dB"); return te::decibelsToVolumeFaderPosition ((float) v);
            case Unita::pan:      entro (-1.0, 1.0, "il pan va da -1 a 1"); return (float) v;
            case Unita::normale:  break;
        }

        entro (0.0, 1.0, "i parametri dei plugin vanno da 0 a 1");
        return b.parametro.valueRange.convertFrom0to1 ((float) v);
    }

    double dalMotore (const Bersaglio& b, float v)
    {
        auto risultato = b.unita == Unita::decibel ? (double) te::volumeFaderPositionToDB (v)
                       : b.unita == Unita::pan     ? (double) v
                                                   : (double) b.parametro.valueRange.convertTo0to1 (v);
        return std::round (risultato * 1000.0) / 1000.0;
    }

    json puntiDi (const Bersaglio& b)
    {
        json punti = json::array();
        auto& curva = b.parametro.getCurve();

        for (int i = 0; i < curva.getNumPoints(); ++i)
            punti.push_back ({ { "tempo_s", sec (curva.getPointTime (i).inSeconds()) }, { "valore", dalMotore (b, curva.getPointValue (i)) } });

        return punti;
    }
}

json automazioneDellaCatena (te::PluginList& lista)
{
    json elenco = json::array();

    for (auto* p : lista)
        for (auto* parametro : p->getAutomatableParameters())
        {
            if (! parametro->hasAutomationPoints())
                continue;

            std::string nome;

            if (auto* volume = dynamic_cast<te::VolumeAndPanPlugin*> (p))
                nome = parametro == volume->volParam.get() ? "volume" : "pan";
            else if (dynamic_cast<te::AuxSendPlugin*> (p) != nullptr)
                nome = "invio: " + utf8 (p->getName().fromFirstOccurrenceOf ("S:", false, false));
            else
                nome = utf8 (p->getName()) + ": " + utf8 (parametro->getParameterName());

            elenco.push_back ({ { "parametro", nome }, { "punti", parametro->getCurve().getNumPoints() } });
        }

    return elenco;
}

json pluginDellaCatena (te::PluginList& lista)
{
    json elenco = json::array();
    int n = 1;

    for (auto* p : pluginUtente (lista))
        elenco.push_back (statoPlugin (*p, n++));

    return elenco;
}

void registraComandiPlugin (Registro& r, Sessione& s, ScansionePlugin& scansione)
{
    const json rifAutomazione = { { "type", { "integer", "string" } } };

    r.aggiungi ({
        "automazione_scrivi",
        "Disegna l'automazione di un parametro nel tempo: tra un punto e l'altro il valore scorre in linea retta (per volume e invio è la corsa del fader, "
        "non i decibel: per una dissolvenza regolare metti più punti), prima del primo e dopo "
        "l'ultimo resta fermo. 'parametro' può essere volume (valori in dB), pan (da -1 a 1), invio (dB, con 'bus'), oppure un parametro "
        "del 'plugin' indicato (da 0 a 1). Finché ci sono punti comandano loro: fader e mix_imposta non hanno effetto duraturo. Sostituisce i punti precedenti, "
        "a meno che 'aggiungi' sia true.",
        schema ({ { "traccia", "", "Numero (da 1), nome, \"selezionata\" oppure \"master\"", true, rifAutomazione },
                  { "parametro", "", "volume, pan, invio, oppure numero o nome del parametro del plugin", true, rifAutomazione },
                  { "plugin", "", "Numero o nome del plugin (solo per i suoi parametri)", false, rifAutomazione },
                  { "bus", "", "Il bus, per 'invio'", false, rifAutomazione },
                  { "punti", "array", "Elenco di {tempo_s, valore}", true,
                    { { "items", { { "type", "object" }, { "required", { "tempo_s", "valore" } },
                                   { "properties", { { "tempo_s", { { "type", "number" }, { "minimum", 0 } } }, { "valore", { { "type", "number" } } } } } } } } },
                  { "aggiungi", "boolean", "true per tenere i punti che ci sono già" } }),
        false,
        [&s] (const json& a)
        {
            auto b = bersaglioDa (s, a);
            auto& curva = b.parametro.getCurve();
            std::vector<std::pair<double, float>> punti;

            // Prima si controlla tutto: con un punto sbagliato la curva resta com'è.
            for (auto& p : a["punti"])
            {
                if (! p.contains ("tempo_s") || ! p.contains ("valore"))
                    throw ErroreComando ("ogni punto vuole 'tempo_s' e 'valore'");

                if (p["tempo_s"].get<double>() < 0.0)
                    throw ErroreComando ("'tempo_s' non può essere negativo");

                punti.emplace_back (p["tempo_s"].get<double>(), versoMotore (b, p["valore"].get<double>()));
            }

            if (punti.empty())
                throw ErroreComando ("'punti' è vuoto: per togliere l'automazione usa automazione_cancella");

            if (! a.value ("aggiungi", false))
                curva.clear();

            for (auto& [tempo, valore] : punti)
                curva.addPoint (te::TimePosition::fromSeconds (tempo), valore, 0.0f);

            b.parametro.updateToFollowCurve (s.edit().getTransport().getPosition());

            return json { { "parametro", b.nome }, { "punti", curva.getNumPoints() } };
        }
    });

    r.aggiungi ({
        "automazione_leggi",
        "Senza 'parametro' dice quali parametri di una traccia sono automatizzati; con 'parametro' (e 'plugin' o 'bus', come in automazione_scrivi) ne elenca i punti.",
        schema ({ { "traccia", "", "Numero (da 1), nome, \"selezionata\" oppure \"master\"", true, rifAutomazione },
                  { "parametro", "", "volume, pan, invio, oppure numero o nome del parametro del plugin", false, rifAutomazione },
                  { "plugin", "", "Numero o nome del plugin", false, rifAutomazione },
                  { "bus", "", "Il bus, per 'invio'", false, rifAutomazione } }),
        false,
        [&s] (const json& a)
        {
            if (! a.contains ("parametro"))
                return json { { "automazione", automazioneDellaCatena (catenaDa (s, a["traccia"]).lista) } };

            auto b = bersaglioDa (s, a);
            return json { { "parametro", b.nome }, { "punti", puntiDi (b) } };
        }
    });

    r.aggiungi ({
        "automazione_cancella",
        "Toglie l'automazione di un parametro: resta il valore che aveva in quel momento e il fader torna a comandare.",
        schema ({ { "traccia", "", "Numero (da 1), nome, \"selezionata\" oppure \"master\"", true, rifAutomazione },
                  { "parametro", "", "volume, pan, invio, oppure numero o nome del parametro del plugin", true, rifAutomazione },
                  { "plugin", "", "Numero o nome del plugin", false, rifAutomazione },
                  { "bus", "", "Il bus, per 'invio'", false, rifAutomazione } }),
        false,
        [&s] (const json& a)
        {
            auto b = bersaglioDa (s, a);
            b.parametro.getCurve().clear();
            return json { { "parametro", b.nome }, { "valore", dalMotore (b, b.parametro.getCurrentValue()) } };
        }
    });

    r.aggiungi ({
        "plugin_scansiona",
        "Cerca i VST3 installati, in background e in un processo separato: un plugin difettoso non ferma Essenza. "
        "Risponde subito; segui l'avanzamento con plugin_scansione_stato. L'elenco resta salvato: serve rifarla solo "
        "dopo aver installato qualcosa. Di norma guarda solo i file nuovi o modificati. Se una scansione è già in corso "
        "non ne avvia un'altra: 'da_capo' viene ignorato.",
        schema ({ { "da_capo", "boolean", "Dimentica tutto e riprova anche i plugin falliti (predefinito: false)" } }),
        false,
        [&s, &scansione] (const json& a)
        {
            scansione.avvia (a.value ("da_capo", false));
            return statoScansione (s, scansione);
        }
    });

    r.aggiungi ({
        "plugin_scansione_stato",
        "Avanzamento della scansione dei plugin: quanti file visti, quale è in corso, quanti plugin noti, "
        "quali file sono falliti (crash o blocco, restano esclusi finché non si riscansiona da capo).",
        schema ({}),
        false,
        [&s, &scansione] (const json&) { return statoScansione (s, scansione); }
    });

    r.aggiungi ({
        "plugin_elenca",
        "Elenca i plugin installati, preferiti per primi. Senza filtro, se ci sono preferiti mostra solo quelli; "
        "con un filtro o con 'tutti' cerca in tutti.",
        schema ({ { "filtro", "string", "Parole da cercare in nome, produttore e categoria (es. \"arturia compressor\")" },
                  { "tipo", "string", "strumento oppure effetto", false, { { "enum", { "strumento", "effetto" } } } },
                  { "tutti", "boolean", "Mostra anche i non preferiti senza filtrare (predefinito: false)" },
                  { "limite", "integer", "Quanti al massimo (predefinito 100)", false, { { "minimum", 1 } } } }),
        false,
        [&s] (const json& a)
        {
            auto preferiti = leggiPreferiti();
            auto filtro = daUtf8 (a.value ("filtro", std::string())).trim();
            auto tipo = a.value ("tipo", std::string());

            // I preferiti possono nascondere gli altri solo se almeno uno è ancora installato.
            auto tipi = tipiNoti (s);
            bool soloPreferiti = filtro.isEmpty() && ! a.value ("tutti", false) && std::any_of (tipi.begin(), tipi.end(),
                [&] (const juce::PluginDescription& d) { return preferiti.contains (d.name, true); });

            std::vector<juce::PluginDescription> scelti;
            int nascosti = 0;

            for (auto& d : tipi)
            {
                if (! corrisponde (d, filtro) || (! tipo.empty() && (tipo == "strumento") != d.isInstrument))
                    continue;

                if (soloPreferiti && ! preferiti.contains (d.name, true))
                    ++nascosti;
                else
                    scelti.push_back (d);
            }

            std::stable_sort (scelti.begin(), scelti.end(), [&] (const auto& x, const auto& y)
            {
                auto px = preferiti.contains (x.name, true), py = preferiti.contains (y.name, true);
                return px != py ? px : x.name.compareIgnoreCase (y.name) < 0;
            });

            auto limite = (size_t) a.value ("limite", 100);
            json elenco = json::array();

            for (size_t i = 0; i < juce::jmin (limite, scelti.size()); ++i)
                elenco.push_back ({ { "nome", utf8 (scelti[i].name) },
                                    { "produttore", utf8 (scelti[i].manufacturerName) },
                                    { "tipo", scelti[i].isInstrument ? "strumento" : "effetto" },
                                    { "categoria", utf8 (scelti[i].category) },
                                    { "preferito", preferiti.contains (scelti[i].name, true) } });

            return json { { "totale", scelti.size() }, { "non_preferiti_nascosti", nascosti }, { "plugin", elenco } };
        }
    });

    r.aggiungi ({
        "plugin_preferito",
        "Aggiunge o toglie un plugin dai preferiti (quelli che plugin_elenca mostra per primi).",
        schema ({ { "plugin", "string", "Nome del plugin (basta una parte, se è inconfondibile)", true },
                  { "preferito", "boolean", "true per aggiungerlo, false per toglierlo (predefinito: true)" } }),
        false,
        [&s] (const json& a)
        {
            auto preferiti = leggiPreferiti();
            auto nome = daUtf8 (a["plugin"].get<std::string>()).trim();

            // Per togliere basta il nome scritto: il plugin nel frattempo può essere stato disinstallato.
            if (a.value ("preferito", true))
                preferiti.addIfNotAlreadyThere (trovaDescrizione (s, a["plugin"].get<std::string>()).name, true);
            else if (preferiti.contains (nome, true))
                preferiti.removeString (nome, true);
            else
                preferiti.removeString (trovaDescrizione (s, a["plugin"].get<std::string>()).name, true);

            scriviPreferiti (preferiti);

            json elenco = json::array();
            for (auto& n : preferiti)
                elenco.push_back (utf8 (n));

            return json { { "preferiti", elenco } };
        }
    });

    r.aggiungi ({
        "plugin_inserisci",
        "Carica un plugin su una traccia o sul master (\"master\": per esempio equalizzatore e limiter su tutto il mix), "
        "prima del volume. Essenza Monitor MIDI va in cima, gli strumenti subito dopo, gli effetti in fondo; 'posizione' cambia l'ordine. "
        "Può impiegare decine di secondi: l'interfaccia si ferma finché non ha finito.",
        schema ({ { "traccia", "", dovePlugin, true, rifTracciaOPlugin },
                  { "plugin", "string", "Nome del plugin (basta una parte, se è inconfondibile)", true },
                  { "posizione", "integer", "Posizione nella catena, da 1 (facoltativa)", false, { { "minimum", 1 } } } }),
        false,
        [&s] (const json& a)
        {
            auto catena = catenaDa (s, a["traccia"]);
            auto desc = trovaDescrizione (s, a["plugin"].get<std::string>());

            if (a.value ("posizione", 1) < 1)
                throw ErroreComando ("'posizione' parte da 1");

            if (desc.isInstrument && catena.traccia == nullptr)
                throw ErroreComando ("sul master vanno solo effetti: uno strumento va su una traccia MIDI o vuota");

            if (desc.isInstrument && (tipoTraccia (*catena.traccia) == "audio" || tipoTraccia (*catena.traccia) == "bus"))
                throw ErroreComando ("la traccia '" + utf8 (catena.nome) + "' è " + tipoTraccia (*catena.traccia) + ": uno strumento va su una traccia MIDI o vuota");

            auto creato = s.edit().getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, desc);
            auto* esterno = dynamic_cast<te::ExternalPlugin*> (creato.get());

            if (esterno == nullptr)
                throw ErroreComando ("impossibile creare il plugin '" + utf8 (desc.name) + "'");

            if (esterno->getAudioPluginInstance() == nullptr)
                throw ErroreComando ("'" + utf8 (desc.name) + "' non si carica: " + utf8 (esterno->getLoadError()));

            // Il Monitor MIDI deve vedere il MIDI prima dello strumento, che lo consuma e non lo passa avanti: va in cima,
            // e uno strumento va subito dopo i monitor che trova in cima (14/11/2026: con Analog Lab inserito dopo, il monitor taceva).
            auto eMonitor = [] (const juce::String& nome) { return nome.containsIgnoreCase ("Monitor MIDI"); };
            auto presenti = pluginUtente (catena.lista);
            auto monitorInCima = 0;
            while (monitorInCima < presenti.size() && eMonitor (presenti[monitorInCima]->getName()))
                ++monitorInCima;

            auto predefinita = eMonitor (desc.name) ? 1 : desc.isInstrument ? monitorInCima + 1 : presenti.size() + 1;
            auto posizione = a.value ("posizione", predefinita);
            auto* successivo = posizione <= presenti.size() ? presenti[posizione - 1]
                             : catena.traccia != nullptr    ? static_cast<te::Plugin*> (catena.traccia->getVolumePlugin())
                                                            : nullptr;

            catena.lista.insertPlugin (creato, successivo != nullptr ? catena.lista.indexOf (successivo) : -1, nullptr);

            auto numero = pluginUtente (catena.lista).indexOf (creato.get()) + 1;
            if (numero == 0)
                throw ErroreComando ("'" + utf8 (catena.nome) + "' non ha accettato il plugin '" + utf8 (desc.name) + "'");

            auto risultato = statoPlugin (*creato, numero);
            risultato["parametri"] = creato->getNumAutomatableParameters();
            return risultato;
        }
    });

    // Essenza Campionatore è un'altra DLL: il file da caricare gli arriva in Documenti\Essenza\Campionatore\richiesta-<casella>.json,
    // dove la casella è il suo parametro «Casella» (lo sceglie il plugin, come il «Log» del Monitor MIDI). Lo legge un suo timer.
    r.aggiungi ({
        "campionatore_carica",
        "Mette un suono in Essenza Campionatore, che lo suona dal MIDI: sulla nota di riferimento com'è, le altre note più acute "
        "o più gravi come un nastro (più acuto vuol dire anche più corto). La sorgente è una clip audio ('clip_traccia' e 'clip': "
        "solo la parte che si sente) oppure un file ('file', con 'inizio_s' e 'durata_s' facoltativi). 'traccia' è dove sta o va "
        "il campionatore; senza, si crea una traccia nuova sotto quella della clip, con il campionatore sopra, e diventa la selezionata. "
        "Il plugin carica entro mezzo secondo: il parametro «Campione» (plugin_parametri) dice cosa ha caricato o perché no.",
        schema ({ { "traccia", "", "Traccia con il campionatore (numero da 1, nome o \"selezionata\"); senza, una traccia nuova", false, rifTracciaOPlugin },
                  { "clip_traccia", "", "Traccia della clip da campionare (numero da 1, nome o \"selezionata\")", false, rifTracciaOPlugin },
                  { "clip", "", "Numero sulla traccia (da 1) o nome della clip", false, rifTracciaOPlugin },
                  { "file", "string", "Percorso assoluto di un file audio, al posto della clip" },
                  { "inizio_s", "number", "Con 'file': da dove, in secondi dall'inizio del file", false, { { "minimum", 0 } } },
                  { "durata_s", "number", "Con 'file': quanto, in secondi (senza: fino alla fine)", false, { { "exclusiveMinimum", 0 } } } }),
        false,
        [&r, &s] (const json& a)
        {
            const juce::String nomeCampionatore ("Essenza Campionatore");

            // La sorgente.
            juce::File file;
            double inizio = 0.0, durata = 0.0;
            juce::String nomeSuono;
            te::AudioTrack* tracciaClip = nullptr;

            if (a.contains ("file"))
            {
                file = percorso (a, "file");
                inizio = a.value ("inizio_s", 0.0);
                durata = a.value ("durata_s", 0.0);
                nomeSuono = file.getFileNameWithoutExtension();
            }
            else if (a.contains ("clip_traccia") && a.contains ("clip"))
            {
                tracciaClip = &trovaTraccia (s, a["clip_traccia"]);
                auto& clip = trovaClip (*tracciaClip, a["clip"]);
                auto* audio = dynamic_cast<te::AudioClipBase*> (&clip);
                if (audio == nullptr)
                    throw ErroreComando ("la clip '" + utf8 (clip.getName()) + "' non è audio: il campionatore suona solo audio");

                // Come in infoTracce: lo scarto è già nel tempo del file, la durata va moltiplicata per la velocità.
                auto velocita = audio->getSpeedRatio() > 0.0 ? audio->getSpeedRatio() : 1.0;
                auto pos = clip.getPosition();
                file = audio->getAudioFile().getFile();
                inizio = pos.getOffset().inSeconds();
                durata = pos.getLength().inSeconds() * velocita;
                nomeSuono = clip.getName();
            }
            else
                throw ErroreComando ("serve una clip ('clip_traccia' e 'clip') oppure un 'file'");

            if (! file.existsAsFile())
                throw ErroreComando ("il file non c'è: " + utf8 (file.getFullPathName()));

            // La traccia del campionatore: quella data, o una nuova sotto la clip.
            te::AudioTrack* traccia = nullptr;
            bool nuova = false;
            if (a.contains ("traccia"))
                traccia = &trovaTraccia (s, a["traccia"]);
            else
            {
                auto& edit = s.edit();
                auto t = tracciaClip != nullptr ? edit.insertNewAudioTrack (te::TrackInsertPoint (nullptr, tracciaClip), nullptr)
                                                : edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr);
                if (t == nullptr)
                    throw ErroreComando ("impossibile creare la traccia");
                t->setName (nomeSuono.toUpperCase() + " CAMP");
                traccia = t.get();
                nuova = true;
            }
            auto numero = te::getAudioTracks (s.edit()).indexOf (traccia) + 1;

            auto trova = [&] () -> te::ExternalPlugin*
            {
                for (auto* p : traccia->pluginList)
                    if (auto* e = dynamic_cast<te::ExternalPlugin*> (p); e != nullptr && e->getName().containsIgnoreCase (nomeCampionatore))
                        return e;
                return nullptr;
            };
            auto* campionatore = trova();
            if (campionatore == nullptr)
            {
                r.trova ("plugin_inserisci")->esegui ({ { "traccia", numero }, { "plugin", utf8 (nomeCampionatore) } });
                campionatore = trova();
            }
            if (campionatore == nullptr || campionatore->getAudioPluginInstance() == nullptr)
                throw ErroreComando ("Essenza Campionatore non si carica su '" + utf8 (traccia->getName()) + "'");

            int casella = 0;
            for (auto* parametro : campionatore->getAudioPluginInstance()->getParameters())
                if (parametro->getName (32) == "Casella")
                    casella = parametro->getCurrentValueAsText().getIntValue();
            if (casella < 2)
                throw ErroreComando ("il campionatore di '" + utf8 (traccia->getName()) + "' non dice la sua casella: ricompila Essenza Campionatore");

            auto cartella = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Essenza").getChildFile ("Campionatore");
            cartella.createDirectory();
            json richiesta = { { "file", utf8 (file.getFullPathName()) }, { "inizio", inizio }, { "durata", durata } };
            if (! cartella.getChildFile ("richiesta-" + juce::String (casella) + ".json").replaceWithText (daUtf8 (richiesta.dump())))
                throw ErroreComando ("non riesco a scrivere in " + utf8 (cartella.getFullPathName()));

            // Cambiando «Campione» il plugin legge subito la richiesta (altrimenti ci pensa il suo timer), e il testo del
            // parametro dice com'è andata.
            json caricato = "in arrivo: il campionatore lo legge entro mezzo secondo";
            for (auto* parametro : campionatore->getAudioPluginInstance()->getParameters())
                if (parametro->getName (32) == "Campione")
                {
                    parametro->setValueNotifyingHost (parametro->getValue() < 0.5f ? 0.9f : 0.1f);
                    auto testo = parametro->getCurrentValueAsText();
                    if (testo.contains ("non caricato"))
                        throw ErroreComando ("il campionatore non ha caricato il suono: " + utf8 (testo));
                    if (! cartella.getChildFile ("richiesta-" + juce::String (casella) + ".json").existsAsFile())
                        caricato = utf8 (testo);
                }

            if (nuova)
                r.trova ("traccia_seleziona")->esegui ({ { "traccia", numero } });

            return json {
                { "caricato", caricato },
                { "traccia", { { "numero", numero }, { "nome", utf8 (traccia->getName()) }, { "nuova", nuova } } },
                { "file", utf8 (file.getFullPathName()) },
                { "inizio_s", sec (inizio) },
                { "durata_s", durata > 0.0 ? json (sec (durata)) : json ("fino alla fine") },
                { "nota", "suona com'è sul parametro Nota del campionatore (di norma C4 = 60), che si cambia con plugin_imposta" }
            };
        }
    });

    r.aggiungi ({
        "plugin_rimuovi",
        "Toglie un plugin da una traccia o dal master.",
        schema ({ { "traccia", "", dovePlugin, true, rifTracciaOPlugin },
                  { "plugin", "", "Numero nella catena (da 1) o nome del plugin", true, rifTracciaOPlugin } }),
        false,
        [&s] (const json& a)
        {
            auto& p = pluginDaArgomenti (s, a);
            auto nome = utf8 (p.getName());
            p.deleteFromParent();
            return json { { "rimosso", nome }, { "plugin", pluginDellaCatena (catenaDa (s, a["traccia"]).lista) } };
        }
    });

    r.aggiungi ({
        "plugin_parametri",
        "Legge i parametri di un plugin: numero, nome, valore da 0 a 1, testo mostrato dal plugin e unità. "
        "Alcuni plugin ne hanno migliaia: usa 'filtro' per cercare, 'inizio' e 'limite' per scorrerli.",
        schema ({ { "traccia", "", dovePlugin, true, rifTracciaOPlugin },
                  { "plugin", "", "Numero nella catena (da 1) o nome del plugin", true, rifTracciaOPlugin },
                  { "filtro", "string", "Parte del nome del parametro (facoltativo)" },
                  { "inizio", "integer", "Da quale risultato partire, da 1 (predefinito 1)", false, { { "minimum", 1 } } },
                  { "limite", "integer", "Quanti al massimo (predefinito 100)", false, { { "minimum", 1 } } } }),
        false,
        [&s] (const json& a)
        {
            auto& p = pluginDaArgomenti (s, a);
            auto parametri = p.getAutomatableParameters();
            auto filtro = daUtf8 (a.value ("filtro", std::string())).trim();
            auto inizio = a.value ("inizio", 1), limite = a.value ("limite", 100);

            json elenco = json::array();
            int corrispondenti = 0;

            for (int i = 0; i < parametri.size(); ++i)
            {
                if (filtro.isNotEmpty() && ! parametri[i]->getParameterName().containsIgnoreCase (filtro))
                    continue;

                ++corrispondenti;

                if (corrispondenti >= inizio && (int) elenco.size() < limite)
                    elenco.push_back (statoParametro (*parametri[i], i + 1));
            }

            return json { { "plugin", utf8 (p.getName()) }, { "totale", corrispondenti }, { "parametri", elenco } };
        }
    });

    r.aggiungi ({
        "plugin_imposta",
        "Cambia un parametro di un plugin e/o lo accende e spegne ('attivo'). Il valore è un numero da 0 a 1, come in "
        "plugin_parametri, oppure un testo nelle unità del plugin (\"1200 Hz\", \"-6 dB\", \"30 ms\", \"Sega\"): lo "
        "converte il plugin stesso, e i plugin di Essenza capiscono anche la virgola e i kHz. Risponde col testo che mostra il "
        "plugin: controllalo, perché alcuni plugin di terzi non sanno leggere il testo.",
        schema ({ { "traccia", "", dovePlugin, true, rifTracciaOPlugin },
                  { "plugin", "", "Numero nella catena (da 1) o nome del plugin", true, rifTracciaOPlugin },
                  { "parametro", "", "Numero (da plugin_parametri) o nome del parametro", false, rifTracciaOPlugin },
                  { "valore", "", "Da 0 a 1, oppure il testo nelle unità del plugin", false, { { "type", { "number", "string" } } } },
                  { "attivo", "boolean", "false per mettere il plugin in bypass, true per riattivarlo" } }),
        true,
        [&s] (const json& a)
        {
            auto& p = pluginDaArgomenti (s, a);

            // Prima si controlla tutto: con un parametro sbagliato non si applica nemmeno il resto.
            if (a.contains ("parametro") != a.contains ("valore"))
                throw ErroreComando ("'parametro' e 'valore' vanno indicati insieme");

            if (! a.contains ("parametro") && ! a.contains ("attivo"))
                throw ErroreComando ("indica 'parametro' e 'valore', oppure 'attivo'");

            json risultato = { { "plugin", utf8 (p.getName()) } };

            if (a.contains ("parametro"))
            {
                int numero = 0;
                auto& parametro = trovaParametro (p, a["parametro"], numero);
                double valore = 0.0;

                if (a["valore"].is_string())
                {
                    auto testo = daUtf8 (a["valore"].get<std::string>()).trim();
                    if (testo.isEmpty())
                        throw ErroreComando ("'valore' è vuoto");
                    valore = parametro.valueRange.convertTo0to1 (
                                 parametro.valueRange.getRange().clipValue (parametro.stringToValue (testo)));
                }
                else
                {
                    valore = a["valore"].get<double>();
                    if (valore < 0.0 || valore > 1.0)
                        throw ErroreComando ("'valore' deve essere compreso tra 0 e 1");
                }

                parametro.setNormalisedParameter ((float) valore, juce::sendNotification);
                risultato["parametro"] = statoParametro (parametro, numero);
            }

            if (a.contains ("attivo"))
                p.setEnabled (a["attivo"].get<bool>());

            risultato["attivo"] = p.isEnabled();
            return risultato;
        }
    });

    r.aggiungi ({
        "plugin_preset",
        "Preset di un plugin. Senza altri parametri elenca i programmi che il plugin espone (molti VST3 ne espongono "
        "pochi o nessuno); 'programma' ne sceglie uno; 'file' carica un preset .vstpreset dal disco.",
        schema ({ { "traccia", "", dovePlugin, true, rifTracciaOPlugin },
                  { "plugin", "", "Numero nella catena (da 1) o nome del plugin", true, rifTracciaOPlugin },
                  { "programma", "", "Numero (da 1) o nome del programma", false, rifTracciaOPlugin },
                  { "file", "string", "Percorso assoluto di un file .vstpreset" } }),
        true,
        [&s] (const json& a)
        {
            auto& p = pluginEsterno (pluginDaArgomenti (s, a));

            if (a.contains ("programma") && a.contains ("file"))
                throw ErroreComando ("indica 'programma' oppure 'file', non tutti e due");

            if (a.contains ("file"))
            {
                auto file = percorso (a, "file");
                juce::MemoryBlock dati;

                if (! file.loadFileAsData (dati))
                    throw ErroreComando ("impossibile leggere il file: " + utf8 (file.getFullPathName()));

                struct CaricaPreset : juce::ExtensionsVisitor
                {
                    explicit CaricaPreset (const juce::MemoryBlock& d) : contenuto (d) {}
                    void visitVST3Client (const VST3Client& c) override    { riuscito = c.setPreset (contenuto); }

                    const juce::MemoryBlock& contenuto;
                    bool riuscito = false;
                };

                CaricaPreset carica (dati);
                p.getAudioPluginInstance()->getExtensions (carica);

                if (! carica.riuscito)
                    throw ErroreComando ("'" + utf8 (p.getName()) + "' non ha accettato il preset: " + utf8 (file.getFileName()));

                // JUCE carica il preset ma non rilegge i parametri: rimettere lo stato lo costringe a farlo,
                // e l'avviso successivo fa arrivare i valori nuovi fino al motore.
                auto* istanza = p.getAudioPluginInstance();
                juce::MemoryBlock statoAttuale;
                istanza->getStateInformation (statoAttuale);
                istanza->setStateInformation (statoAttuale.getData(), (int) statoAttuale.getSize());
                istanza->updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged (true));

                return json { { "plugin", utf8 (p.getName()) }, { "preset_caricato", utf8 (file.getFullPathName()) } };
            }

            auto totale = p.getNumPrograms();

            if (a.contains ("programma"))
            {
                auto& rif = a["programma"];
                int scelto = -1;

                if (rif.is_number_integer())
                {
                    scelto = rif.get<int>() - 1;
                }
                else
                {
                    auto nome = daUtf8 (rif.get<std::string>()).trim();
                    for (int i = 0; i < totale && scelto < 0; ++i)
                        if (p.getProgramName (i).equalsIgnoreCase (nome))
                            scelto = i;
                }

                if (scelto < 0 || scelto >= totale)
                    throw ErroreComando ("programma inesistente: '" + utf8 (p.getName()) + "' ne ha " + std::to_string (totale));

                p.setCurrentProgram (scelto, true);
                return json { { "plugin", utf8 (p.getName()) }, { "programma", scelto + 1 }, { "nome", utf8 (p.getProgramName (scelto)) } };
            }

            json programmi = json::array();
            for (int i = 0; i < totale; ++i)
                programmi.push_back ({ { "numero", i + 1 }, { "nome", utf8 (p.getProgramName (i)) } });

            return json { { "plugin", utf8 (p.getName()) }, { "corrente", p.getCurrentProgram() + 1 }, { "programmi", programmi } };
        }
    });

    r.aggiungi ({
        "plugin_finestra",
        "Apre o chiude la finestra di un plugin sullo schermo dell'utente.",
        schema ({ { "traccia", "", dovePlugin, true, rifTracciaOPlugin },
                  { "plugin", "", "Numero nella catena (da 1) o nome del plugin", true, rifTracciaOPlugin },
                  { "azione", "string", "apri, chiudi, alterna (predefinito: apri)", false,
                    { { "enum", { "apri", "chiudi", "alterna" } } } } }),
        true,
        [&s] (const json& a)
        {
            auto& p = pluginEsterno (pluginDaArgomenti (s, a));
            auto& finestra = *p.windowState;
            auto azione = a.value ("azione", std::string ("apri"));

            if (azione == "alterna")
                azione = finestra.isWindowShowing() ? "chiudi" : "apri";

            if (azione == "apri")
            {
                finestra.showWindowExplicitly();

                if (! finestra.isWindowShowing())
                    throw ErroreComando ("la finestra di '" + utf8 (p.getName())
                                         + "' non si apre: il plugin non ha un'interfaccia, o c'è una finestra di dialogo aperta");
            }
            else if (azione == "chiudi")
            {
                finestra.closeWindowExplicitly();
            }
            else
            {
                throw ErroreComando ("azione sconosciuta: " + azione);
            }

            return json { { "plugin", utf8 (p.getName()) }, { "finestra_aperta", finestra.isWindowShowing() } };
        }
    });
}
