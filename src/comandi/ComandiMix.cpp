#include "ComandiMix.h"
#include "Aiuti.h"

Misuratori::Misuratori (Sessione& s) : sessione (s)
{
    timerCallback();
    startTimerHz (2);
}

Misuratori::~Misuratori()
{
    stopTimer();

    for (auto& [id, v] : voci)
        if (v.misuratore != nullptr)
            v.misuratore->removeClient (*v.cliente);

    if (misuratoreMaster != nullptr)
        misuratoreMaster->removeClient (clienteMaster);
}

// Il misuratore del master vive nel contesto di riproduzione, che cambia col progetto e con la scheda audio.
void Misuratori::agganciaMaster()
{
    auto* contesto = sessione.edit().getCurrentPlaybackContext();
    auto* attuale = contesto != nullptr ? &contesto->masterLevels : nullptr;

    if (misuratoreMaster.get() == attuale)
        return;

    if (misuratoreMaster != nullptr)
        misuratoreMaster->removeClient (clienteMaster);

    misuratoreMaster = attuale;

    if (attuale != nullptr)
        attuale->addClient (clienteMaster);
}

// Aggancia le tracce nuove e dimentica quelle sparite (traccia rimossa o progetto chiuso).
void Misuratori::timerCallback()
{
    agganciaMaster();

    for (auto v = voci.begin(); v != voci.end();)
        v = v->second.misuratore == nullptr ? voci.erase (v) : std::next (v);

    for (auto* t : te::getAudioTracks (sessione.edit()))
    {
        auto id = t->itemID.getRawID();
        auto* plugin = t->getLevelMeterPlugin();

        if (plugin == nullptr || voci.count (id) > 0)
            continue;

        auto& v = voci[id];
        v.misuratore = &plugin->measurer;
        v.cliente = std::make_unique<te::LevelMeasurer::Client>();
        plugin->measurer.addClient (*v.cliente);
    }
}

json Misuratori::leggi()
{
    timerCallback();

    json tracce = json::array();
    int numero = 1;

    for (auto* t : te::getAudioTracks (sessione.edit()))
    {
        auto picco = -100.0f;
        auto v = voci.find (t->itemID.getRawID());

        if (v != voci.end())
            picco = juce::jmax (v->second.cliente->getAndClearAudioLevel (0).dB,
                                v->second.cliente->getAndClearAudioLevel (1).dB);

        tracce.push_back ({ { "numero", numero++ }, { "nome", utf8 (t->getName()) },
                            { "picco_db", std::round ((double) picco * 10.0) / 10.0 } });
    }

    auto piccoMaster = juce::jmax (clienteMaster.getAndClearAudioLevel (0).dB, clienteMaster.getAndClearAudioLevel (1).dB);

    return { { "tracce", tracce }, { "master", { { "picco_db", std::round ((double) piccoMaster * 10.0) / 10.0 } } } };
}

namespace
{
    json statoMix (te::AudioTrack& t, int numero)
    {
        json j = { { "numero", numero }, { "nome", utf8 (t.getName()) }, { "muto", t.isMuted (false) }, { "solo", t.isSolo (false) } };

        if (auto* v = t.getVolumePlugin())
            j.update (statoVolume (*v));

        return j;
    }
}

void registraComandiMix (Registro& r, Sessione& s, Misuratori& misuratori)
{
    const json rifTraccia = { { "type", { "integer", "string" } } };
    const json booleanoOAlterna = { { "type", { "boolean", "string" } } };

    r.aggiungi ({
        "mix_imposta",
        "Volume, pan, mute e solo di una traccia; \"master\" è il volume generale, che ha solo volume e pan. Senza altri "
        "parametri legge lo stato attuale. 'volume' è la posizione del fader da 0 a 1 (comodo per i controlli MIDI), "
        "'volume_db' il valore in decibel.",
        schema ({ { "traccia", "", "Numero (da 1), nome, \"selezionata\" oppure \"master\"", true, rifTraccia },
                  { "volume", "number", "Posizione del fader da 0 a 1", false, { { "minimum", 0 }, { "maximum", 1 } } },
                  { "volume_db", "number", "Volume in dB (da -100 a +6)", false, { { "minimum", -100 }, { "maximum", 6 } } },
                  { "pan", "number", "Da -1 (sinistra) a 1 (destra)", false, { { "minimum", -1 }, { "maximum", 1 } } },
                  { "muto", "", "true, false oppure \"alterna\"", false, booleanoOAlterna },
                  { "solo", "", "true, false oppure \"alterna\"", false, booleanoOAlterna } }),
        true,
        [&s] (const json& a)
        {
            auto master = eMaster (a["traccia"]);
            auto* t = master ? nullptr : &trovaTraccia (s, a["traccia"]);
            auto* volume = master ? s.edit().getMasterVolumePlugin().get() : t->getVolumePlugin();

            // Prima si controlla tutto: con un parametro sbagliato non si applica nemmeno il resto.
            if (master && (a.contains ("muto") || a.contains ("solo")))
                throw ErroreComando ("il master ha solo volume e pan");

            if (a.contains ("volume") && a.contains ("volume_db"))
                throw ErroreComando ("indica 'volume' oppure 'volume_db', non tutti e due");

            if ((a.contains ("volume") || a.contains ("volume_db") || a.contains ("pan")) && volume == nullptr)
                throw ErroreComando ("la traccia non ha il plugin del volume");

            auto entro = [&a] (const char* nome, double minimo, double massimo)
            {
                if (a.contains (nome) && (a[nome].get<double>() < minimo || a[nome].get<double>() > massimo))
                    throw ErroreComando (std::string ("'") + nome + "' deve essere tra " + std::to_string ((int) minimo)
                                         + " e " + std::to_string ((int) massimo));
            };

            entro ("volume", 0.0, 1.0);
            entro ("volume_db", -100.0, 6.0);
            entro ("pan", -1.0, 1.0);

            auto muto = a.contains ("muto") && nuovoStato (a["muto"], t->isMuted (false), "muto");
            auto solo = a.contains ("solo") && nuovoStato (a["solo"], t->isSolo (false), "solo");

            if (a.contains ("volume"))      volume->setSliderPos ((float) a["volume"].get<double>());
            if (a.contains ("volume_db"))   volume->setVolumeDb ((float) a["volume_db"].get<double>());
            if (a.contains ("pan"))         volume->setPan ((float) a["pan"].get<double>());
            if (a.contains ("muto"))        t->setMute (muto);
            if (a.contains ("solo"))        t->setSolo (solo);

            if (master)
            {
                auto stato = statoVolume (*volume);
                stato["nome"] = "Master";
                return stato;
            }

            return statoMix (*t, te::getAudioTracks (s.edit()).indexOf (t) + 1);
        }
    });

    r.aggiungi ({
        "bus_crea",
        "Crea un bus effetti: una traccia senza clip che riceve gli invii delle altre. Ci si caricano gli effetti con plugin_inserisci "
        "(per esempio un riverbero con il mix al 100%) e si regola con mix_imposta. Resta udibile quando un'altra traccia è in solo. "
        "Le tracce ci arrivano con invio_imposta. Si elimina con traccia_rimuovi, che toglie anche gli invii.",
        schema ({ { "nome", "string", "Nome del bus, per esempio Riverbero", true } }),
        false,
        [&s] (const json& a)
        {
            auto& edit = s.edit();
            auto nome = daUtf8 (a["nome"].get<std::string>()).trim();

            if (nome.isEmpty())
                throw ErroreComando ("il nome del bus non può essere vuoto");

            juce::BigInteger occupati;
            for (auto* t : te::getAudioTracks (edit))
                if (auto n = numeroBus (*t); n >= 0)
                    occupati.setBit (n);

            auto numero = occupati.findNextClearBit (0);
            if (numero >= 32)
                throw ErroreComando ("il motore ammette al massimo 32 bus");

            auto traccia = edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr);
            auto plugin = edit.getPluginCache().createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {});
            auto* ritorno = dynamic_cast<te::AuxReturnPlugin*> (plugin.get());

            if (traccia == nullptr || ritorno == nullptr)
                throw ErroreComando ("impossibile creare il bus");

            ritorno->busNumber = numero;
            edit.setAuxBusName (numero, nome);
            traccia->pluginList.insertPlugin (plugin, 0, nullptr);
            traccia->setName (nome);
            traccia->setSoloIsolate (true);

            return statoMix (*traccia, te::getAudioTracks (edit).indexOf (traccia.get()) + 1);
        }
    });

    r.aggiungi ({
        "invio_imposta",
        "Manda una traccia a un bus, dopo il suo fader: se abbassi la traccia scende anche l'invio. La prima volta crea l'invio, a -12 dB "
        "se non indichi il volume. Con 'rimuovi' lo toglie. 'volume' è la posizione da 0 a 1 (comodo per i controlli MIDI), 'volume_db' il valore in decibel.",
        schema ({ { "traccia", "", "La traccia che manda: numero (da 1), nome oppure \"selezionata\"", true, rifTraccia },
                  { "bus", "", "Il bus che riceve: numero o nome della sua traccia", true, rifTraccia },
                  { "volume", "number", "Da 0 a 1", false, { { "minimum", 0 }, { "maximum", 1 } } },
                  { "volume_db", "number", "Da -100 a +6", false, { { "minimum", -100 }, { "maximum", 6 } } },
                  { "muto", "", "true, false oppure \"alterna\"", false, booleanoOAlterna },
                  { "rimuovi", "boolean", "true per togliere l'invio" } }),
        true,
        [&s] (const json& a)
        {
            auto& t = trovaTraccia (s, a["traccia"]);
            auto& bus = trovaTraccia (s, a["bus"]);
            auto numero = numeroBus (bus);

            if (numero < 0)
                throw ErroreComando ("'" + utf8 (bus.getName()) + "' non è un bus: crealo con bus_crea");

            if (numeroBus (t) >= 0)
                throw ErroreComando ("'" + utf8 (t.getName()) + "' è un bus: un bus non manda ad altri bus");

            if (a.contains ("volume") && a.contains ("volume_db"))
                throw ErroreComando ("indica 'volume' oppure 'volume_db', non tutti e due");

            if (a.contains ("volume") && (a["volume"].get<double>() < 0.0 || a["volume"].get<double>() > 1.0))
                throw ErroreComando ("'volume' deve essere tra 0 e 1");

            if (a.contains ("volume_db") && (a["volume_db"].get<double>() < -100.0 || a["volume_db"].get<double>() > 6.0))
                throw ErroreComando ("'volume_db' deve essere tra -100 e 6");

            te::AuxSendPlugin* invio = nullptr;

            for (auto* p : t.pluginList)
                if (auto* candidato = dynamic_cast<te::AuxSendPlugin*> (p); candidato != nullptr && candidato->getBusNumber() == numero)
                    invio = candidato;

            if (a.value ("rimuovi", false))
            {
                if (invio == nullptr)
                    throw ErroreComando ("'" + utf8 (t.getName()) + "' non manda a '" + utf8 (bus.getName()) + "'");

                invio->deleteFromParent();
            }
            else
            {
                auto muto = a.contains ("muto") && nuovoStato (a["muto"], invio != nullptr && invio->isMute(), "muto");

                if (invio == nullptr)
                {
                    auto plugin = s.edit().getPluginCache().createNewPlugin (te::AuxSendPlugin::xmlTypeName, {});
                    invio = dynamic_cast<te::AuxSendPlugin*> (plugin.get());

                    if (invio == nullptr || t.getVolumePlugin() == nullptr)
                        throw ErroreComando ("impossibile creare l'invio");

                    invio->busNumber = numero;
                    invio->setGainDb (-12.0f);
                    t.pluginList.insertPlugin (plugin, t.pluginList.indexOf (t.getVolumePlugin()) + 1, nullptr);
                }

                if (a.contains ("volume"))      invio->gain->setParameter ((float) a["volume"].get<double>(), juce::sendNotification);
                if (a.contains ("volume_db"))   invio->setGainDb ((float) a["volume_db"].get<double>());
                if (a.contains ("muto"))        invio->setMute (muto);
            }

            return json { { "traccia", utf8 (t.getName()) }, { "invii", statoInvii (t) } };
        }
    });

    r.aggiungi ({
        "livelli",
        "Il picco in dB di ogni traccia e del master (dopo plugin e volume generale) dall'ultima lettura (-100 = silenzio). Serve a Claude per sapere se una traccia "
        "sta suonando davvero, senza orecchie: leggi una volta per azzerare, aspetta, leggi di nuovo.",
        schema ({}),
        false,
        [&misuratori] (const json&) { return misuratori.leggi(); }
    });
}
