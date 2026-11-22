#include "ComandiRegistrazione.h"
#include "Aiuti.h"
#include "Loudness.h"
#include "../midi/MappeMidi.h"

void BaseInRegistrazione::taci()
{
    editDelleMute = &sessione.edit();
    mute.clear();

    for (auto* t : te::getAudioTracks (sessione.edit()))
    {
        if (ingressoArmato (*t) == nullptr && ! t->isMuted (false))
        {
            t->setMute (true);
            mute.push_back (t->itemID);
        }
    }
}

void BaseInRegistrazione::ripristina()
{
    if (editDelleMute == &sessione.edit())
        for (auto* t : te::getAudioTracks (sessione.edit()))
            if (std::find (mute.begin(), mute.end(), t->itemID) != mute.end())
                t->setMute (false);

    mute.clear();
    sessione.sendChangeMessage();
}

void BaseInRegistrazione::timerCallback()
{
    if (! mute.empty() && (editDelleMute != &sessione.edit() || ! sessione.edit().getTransport().isRecording()))
        ripristina();
}

namespace
{
    bool eAudio (te::InputDeviceInstance& i)
    {
        return i.getInputDevice().getDeviceType() == te::InputDevice::waveDevice;
    }

    // Da dove si può registrare: i canali della scheda audio e le tastiere.
    std::vector<te::InputDeviceInstance*> disponibili (Sessione& s, MappeMidi& mappe)
    {
        s.edit().getTransport().ensureContextAllocated();

        std::vector<te::InputDeviceInstance*> elenco;

        for (auto* i : s.edit().getAllInputDevices())
        {
            auto& d = i->getInputDevice();
            auto tastiera = mappe.eTastiera (d);

            if (d.isEnabled() && (eAudio (*i) || tastiera))
                elenco.push_back (i);
        }

        return elenco;
    }

    // Gli ingressi che corrispondono a un nome: uno solo, oppure tutte le tastiere.
    std::vector<te::InputDeviceInstance*> ingressiDaNome (Sessione& s, MappeMidi& mappe, const juce::String& nome)
    {
        std::vector<te::InputDeviceInstance*> scelti;

        for (auto* i : disponibili (s, mappe))
            if (nome == nomeTastiere ? ! eAudio (*i) : i->getInputDevice().getName() == nome)
                scelti.push_back (i);

        if (scelti.empty())
            throw ErroreComando (nome == nomeTastiere ? std::string ("nessuna tastiera disponibile")
                                                      : "non c'è l'ingresso '" + utf8 (nome) + "': vedi il comando 'ingressi'");

        return scelti;
    }

    void disarma (te::AudioTrack& t)
    {
        for (auto* i : t.edit.getAllInputDevices())
        {
            if (! i->isRecordingEnabled (t.itemID))
                continue;

            i->setRecordingEnabled (t.itemID, false);

            // Le tastiere restano collegate per suonare; un canale audio non deve restare appeso alla traccia.
            if (eAudio (*i))
            {
                auto esito = i->removeTarget (t.itemID, nullptr);
                if (esito.failed())
                    throw ErroreComando (utf8 (esito.getErrorMessage()));
            }
        }
    }

    void arma (Sessione& s, MappeMidi& mappe, te::AudioTrack& t)
    {
        auto nome = ingressoDellaTraccia (t);
        if (nome.isEmpty())
            throw ErroreComando ("nessun ingresso disponibile: controlla la scheda audio");

        auto scelti = ingressiDaNome (s, mappe, nome);
        auto audio = eAudio (*scelti.front());

        richiediTipo (t, audio ? "audio" : "midi");
        disarma (t);

        for (auto* i : scelti)
        {
            if (! te::isOnTargetTrack (*i, t, 0))
            {
                auto esito = i->setTarget (t.itemID, true, nullptr, 0);
                if (! esito)
                    throw ErroreComando (utf8 (esito.error()));
            }

            i->setRecordingEnabled (t.itemID, true);

            // Spento salvo richiesta: con il microfono aperto il modo automatico del motore può innescare.
            if (audio)
                i->getInputDevice().setMonitorMode (t.state.getProperty (idMonitor, false) ? te::InputDevice::MonitorMode::on
                                                                                           : te::InputDevice::MonitorMode::off);
        }
    }

    json statoIngresso (te::AudioTrack& t, int numero)
    {
        return { { "numero", numero }, { "nome", utf8 (t.getName()) }, { "ingresso", utf8 (ingressoDellaTraccia (t)) },
                 { "monitor", (bool) t.state.getProperty (idMonitor, false) }, { "armata", ingressoArmato (t) != nullptr } };
    }

    // Una clip può essere stata aggiunta dopo l'arm: la regola del tipo vale anche per quello che si sta per registrare.
    void controllaArmate (Sessione& s)
    {
        auto armate = 0;

        for (auto* t : te::getAudioTracks (s.edit()))
        {
            if (auto* i = ingressoArmato (*t))
            {
                richiediTipo (*t, eAudio (*i) ? "audio" : "midi");
                ++armate;
            }
        }

        if (armate == 0)
            throw ErroreComando ("nessuna traccia è armata: usa traccia_arm");
    }

    // Il render isola le tracce che riceve e ignora mute e solo: quelle che non si sentono non vanno passate.
    juce::BigInteger tracceCheSiSentono (te::Edit& edit)
    {
        auto tutte = te::getAllTracks (edit);
        auto soloAttivo = false;

        for (auto* t : te::getAudioTracks (edit))
            soloAttivo = soloAttivo || t->isSolo (false);

        juce::BigInteger scelte;

        for (int i = 0; i < tutte.size(); ++i)
        {
            auto* audio = dynamic_cast<te::AudioTrack*> (tutte[i]);

            // Un bus isolato continua a suonare gli effetti della traccia in solo.
            scelte.setBit (i, audio == nullptr || (! audio->isMuted (false) && (! soloAttivo || audio->isSolo (false) || audio->isSoloIsolate (false))));
        }

        return scelte;
    }

    // Il render del motore senza finestre di avanzamento. A 32 bit è in virgola mobile: quello che supera 0 dB non viene tagliato e si può misurare.
    bool renderizza (te::Edit& edit, const juce::File& file, const juce::BigInteger& tracce, bool plugin, bool master, double coda, int bit)
    {
        const te::Edit::ScopedRenderStatus inRender (edit, true);

        te::Track::Array elenco;
        auto tutte = te::getAllTracks (edit);
        for (auto i = tracce.findNextSetBit (0); i != -1; i = tracce.findNextSetBit (i + 1))
            elenco.add (tutte[i]);

        const te::FreezePointPlugin::ScopedTrackSoloIsolator isolatore (edit, elenco);

        te::TransportControl::stopAllTransports (edit.engine, false, true);
        te::Renderer::turnOffAllPlugins (edit);

        te::Renderer::Parameters p (edit);
        p.destFile = file;
        p.audioFormat = edit.engine.getAudioFileFormatManager().getWavFormat();
        p.bitDepth = bit;
        p.sampleRateForAudio = edit.engine.getDeviceManager().getSampleRate();
        p.blockSizeForAudio = edit.engine.getDeviceManager().getBlockSize();
        p.time = { te::TimePosition(), edit.getLength() + te::TimeDuration::fromSeconds (coda) };
        p.usePlugins = plugin;
        p.useMasterPlugins = master;
        p.tracksToDo = tracce;
        p.canRenderInMono = false;

        {
            te::Renderer::RenderTask lavoro ({}, p, nullptr, nullptr);

            while (lavoro.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain)
            {}
        }

        te::Renderer::turnOffAllPlugins (edit);

        // Il render ferma il trasporto e spegne i plugin: si rimette in piedi la riproduzione.
        edit.getTransport().ensureContextAllocated();

        return file.existsAsFile();
    }

    void wavInFlac (const juce::File& wav, const juce::File& destinazione)
    {
        juce::AudioFormatManager formati;
        formati.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> lettore (formati.createReaderFor (wav));

        destinazione.deleteFile();
        auto flusso = std::make_unique<juce::FileOutputStream> (destinazione);
        juce::FlacAudioFormat flac;

        if (lettore == nullptr || ! flusso->openedOk())
            throw ErroreComando ("impossibile scrivere " + utf8 (destinazione.getFullPathName()));

        std::unique_ptr<juce::AudioFormatWriter> scrittore (flac.createWriterFor (flusso.get(), lettore->sampleRate, lettore->numChannels, 24, {}, 0));

        if (scrittore == nullptr)
            throw ErroreComando ("FLAC non disponibile");

        flusso.release();   // ora è dello scrittore

        if (! scrittore->writeFromAudioReader (*lettore, 0, -1))
            throw ErroreComando ("scrittura FLAC non riuscita: " + utf8 (destinazione.getFullPathName()));
    }

    // L'MP3 lo fa ffmpeg: il motore non ha un codificatore, e ffmpeg c'è già per i video.
    void wavInMp3 (const juce::File& wav, const juce::File& destinazione)
    {
        juce::ChildProcess processo;
        juce::StringArray comando { "ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", wav.getFullPathName(), "-b:a", "320k", destinazione.getFullPathName() };

        if (! processo.start (comando))
            throw ErroreComando ("per l'MP3 serve ffmpeg nel PATH: non l'ho trovato");

        auto uscita = processo.readAllProcessOutput();

        if (! processo.waitForProcessToFinish (300000) || processo.getExitCode() != 0 || ! destinazione.existsAsFile())
            throw ErroreComando ("ffmpeg non è riuscito: " + utf8 (uscita.trim()));
    }

    double decibel (double gain)
    {
        return std::round ((double) juce::Decibels::gainToDecibels ((float) gain, -100.0f) * 10.0) / 10.0;
    }

    json statoMisura (const MisuraAudio& m)
    {
        auto lu = [] (double v) { return std::round (v * 10.0) / 10.0; };

        return { { "durata_s", sec (m.durata) },
                 { "lufs", lu (m.lufs) },
                 { "lufs_breve_max", lu (m.lufsBreve) },
                 { "lufs_momentaneo_max", lu (m.lufsMomentaneo) },
                 { "gamma_lu", lu (m.gamma) },
                 { "picco_db", decibel (m.picco) },
                 { "picco_vero_db", decibel (m.piccoVero) },
                 { "campioni_tagliati", m.tagliati } };
    }

    juce::File fileTemporaneo()
    {
        return juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("essenza analisi", ".wav");
    }

    float piccoDelFile (const juce::File& file)
    {
        juce::AudioFormatManager formati;
        formati.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> lettore (formati.createReaderFor (file));
        if (lettore == nullptr)
            return 0.0f;

        float bassoS = 0, altoS = 0, bassoD = 0, altoD = 0;
        lettore->readMaxLevels (0, lettore->lengthInSamples, bassoS, altoS, bassoD, altoD);

        return juce::jmax (-bassoS, altoS, -bassoD, altoD);
    }
}

void registraComandiRegistrazione (Registro& r, Sessione& s, MappeMidi& mappe, BaseInRegistrazione& base)
{
    r.aggiungi ({
        "ingressi",
        "Elenca da dove si può registrare: i canali della scheda audio e le tastiere MIDI, con la traccia su cui sono armati, "
        "e le coppie di canali che possono diventare un ingresso stereo.",
        schema ({}),
        false,
        [&s, &mappe] (const json&)
        {
            auto tracce = te::getAudioTracks (s.edit());
            json elenco = json::array(), coppie = json::array();

            for (auto* i : disponibili (s, mappe))
            {
                json j = { { "nome", utf8 (i->getInputDevice().getName()) }, { "tipo", eAudio (*i) ? "audio" : "midi" }, { "traccia", nullptr } };

                for (int n = 0; n < tracce.size(); ++n)
                    if (i->isRecordingEnabled (tracce[n]->itemID))
                        j["traccia"] = n + 1;

                elenco.push_back (j);
            }

            auto& dm = s.engine.getDeviceManager();

            if (auto* d = dm.deviceManager.getCurrentAudioDevice())
            {
                auto nomi = d->getInputChannelNames();

                for (int c = 0; c + 1 < nomi.size(); c += 2)
                    coppie.push_back ({ { "canale", c + 1 }, { "nomi", utf8 (nomi[c] + " + " + nomi[c + 1]) }, { "stereo", dm.isDeviceInChannelStereo (c) } });
            }

            return json { { "ingressi", elenco }, { "coppie", coppie } };
        }
    });

    r.aggiungi ({
        "ingresso_stereo",
        "Unisce due canali della scheda in un ingresso stereo, o li separa. Vale per tutta la scheda, non per il progetto: "
        "i canali singoli spariscono dall'elenco e le tracce che li usavano vanno riassegnate con traccia_ingresso.",
        schema ({ { "canale", "integer", "Uno dei due canali, da 1 (3 e 4 sono la stessa coppia)", true, { { "minimum", 1 } } },
                  { "stereo", "boolean", "true per unirli, false per separarli", true } }),
        false,
        [&s, &mappe] (const json& a)
        {
            if (s.edit().getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            auto& dm = s.engine.getDeviceManager();
            auto* d = dm.deviceManager.getCurrentAudioDevice();
            auto canale = a["canale"].get<int>() - 1;

            if (d == nullptr || (canale & ~1) + 1 >= d->getInputChannelNames().size())
                throw ErroreComando ("la scheda audio non ha il canale " + std::to_string (canale + 1));

            // Chi era armato su quei canali va staccato prima che gli ingressi cambino.
            for (auto* t : te::getAudioTracks (s.edit()))
                if (auto* i = ingressoArmato (*t))
                    if (eAudio (*i))
                        for (auto& c : static_cast<te::WaveInputDevice&> (i->getInputDevice()).getChannels())
                            if ((c.indexInDevice & ~1) == (canale & ~1))
                                disarma (*t);

            dm.setDeviceInChannelStereo (canale, a["stereo"].get<bool>());
            dm.dispatchPendingUpdates();
            dm.saveSettings();

            json elenco = json::array();
            for (auto* i : disponibili (s, mappe))
                if (eAudio (*i))
                    elenco.push_back (utf8 (i->getInputDevice().getName()));

            return json { { "ingressi_audio", elenco } };
        }
    });

    r.aggiungi ({
        "traccia_ingresso",
        "Sceglie da dove registra una traccia: 'ingresso' è un nome dal comando 'ingressi', oppure \"Tastiere\" per tutte le tastiere. "
        "Senza una scelta una traccia MIDI usa le tastiere, le altre il primo canale della scheda. 'monitor' a true fa ascoltare "
        "l'ingresso audio attraverso Essenza quando la traccia è armata (spento di norma, per non innescare).",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, { { "type", { "integer", "string" } } } },
                  { "ingresso", "string", "Nome esatto, oppure \"Tastiere\" (facoltativo)" },
                  { "monitor", "boolean", "true per ascoltare l'ingresso quando la traccia è armata (facoltativo)" } }),
        true,
        [&s, &mappe] (const json& a)
        {
            auto& t = trovaTraccia (s, a["traccia"]);

            if (s.edit().getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            if (a.contains ("ingresso"))
            {
                auto nome = daUtf8 (a["ingresso"].get<std::string>());
                richiediTipo (t, eAudio (*ingressiDaNome (s, mappe, nome).front()) ? "audio" : "midi");
                t.state.setProperty (idIngresso, nome, nullptr);
            }

            if (a.contains ("monitor"))
            {
                if (a["monitor"].get<bool>() && ! eAudio (*ingressiDaNome (s, mappe, ingressoDellaTraccia (t)).front()))
                    throw ErroreComando ("le tastiere si ascoltano sempre: 'monitor' vale solo per gli ingressi audio");

                t.state.setProperty (idMonitor, a["monitor"].get<bool>(), nullptr);
            }

            if (ingressoArmato (t) != nullptr && (a.contains ("ingresso") || a.contains ("monitor")))
                arma (s, mappe, t);

            return statoIngresso (t, te::getAudioTracks (s.edit()).indexOf (&t) + 1);
        }
    });

    r.aggiungi ({
        "traccia_arm",
        "Arma o disarma una traccia per la registrazione, con l'ingresso scelto da traccia_ingresso. Finché una traccia è armata "
        "le sue tastiere restano lì anche se si seleziona un'altra traccia.",
        schema ({ { "traccia", "", "Numero (da 1), nome oppure \"selezionata\"", true, { { "type", { "integer", "string" } } } },
                  { "armata", "", "true (se omesso), false oppure \"alterna\"", false, { { "type", { "boolean", "string" } } } } }),
        true,
        [&s, &mappe] (const json& a)
        {
            auto& t = trovaTraccia (s, a["traccia"]);

            if (s.edit().getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            auto gia = ingressoArmato (t) != nullptr;

            if (! (a.contains ("armata") ? nuovoStato (a["armata"], gia, "armata") : true))
                disarma (t);
            else if (! gia)
                arma (s, mappe, t);

            return statoIngresso (t, te::getAudioTracks (s.edit()).indexOf (&t) + 1);
        }
    });

    r.aggiungi ({
        "registra_base",
        "Decide se le tracce non armate suonano durante la registrazione (la scelta si salva col progetto). Se non suonano, "
        "restano mute solo finché si registra.",
        schema ({ { "suona", "", "true, false oppure \"alterna\"", true, { { "type", { "boolean", "string" } } } } }),
        true,
        [&s] (const json& a)
        {
            if (s.edit().getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            impostaBaseSuona (s.edit(), nuovoStato (a["suona"], baseSuona (s.edit()), "suona"));

            return json { { "base_suona", baseSuona (s.edit()) } };
        }
    });

    r.aggiungi ({
        "metronomo",
        "Accende o spegne il metronomo. Si salva col progetto e segue il tempo e il metro di tempo_imposta. Non finisce mai nelle "
        "esportazioni né nelle registrazioni dagli ingressi veri. Senza parametri legge lo stato.",
        schema ({ { "attivo", "", "true, false oppure \"alterna\"", false, { { "type", { "boolean", "string" } } } },
                  { "solo_in_registrazione", "boolean", "true per sentirlo solo mentre si registra (facoltativo)" },
                  { "volume", "number", "Da 0.2 a 1 (facoltativo)", false, { { "minimum", 0.2 }, { "maximum", 1 } } } }),
        true,
        [&s] (const json& a)
        {
            auto& edit = s.edit();

            if (a.contains ("attivo"))
                edit.clickTrackEnabled = nuovoStato (a["attivo"], edit.clickTrackEnabled.get(), "attivo");

            if (a.contains ("solo_in_registrazione"))
                edit.clickTrackRecordingOnly = a["solo_in_registrazione"].get<bool>();

            if (a.contains ("volume"))
                edit.setClickTrackVolume ((float) a["volume"].get<double>());

            return statoMetronomo (edit);
        }
    });

    r.aggiungi ({
        "preroll",
        "Quanto parte prima la registrazione: il trasporto torna indietro, si sentono il click e la base, e si registra solo dal punto "
        "di partenza. Il click del pre-roll suona anche a metronomo spento. Non riguarda la riproduzione. 'alterna' passa da nessuno "
        "a 1 misura e viceversa. Vale per tutti i progetti.",
        schema ({ { "durata", "string", "nessuno, 1 battito, 2 battiti, 1 misura, 2 misure, alterna", true,
                    { { "enum", { "nessuno", "1 battito", "2 battiti", "1 misura", "2 misure", "alterna" } } } } }),
        true,
        [&s] (const json& a)
        {
            auto& edit = s.edit();
            auto durata = a["durata"].get<std::string>();

            if (edit.getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            if (durata == "alterna")
                durata = edit.getCountInMode() == te::Edit::CountIn::none ? "1 misura" : "nessuno";

            if (durata != "nessuno" && durata != "1 battito" && durata != "2 battiti" && durata != "1 misura" && durata != "2 misure")
                throw ErroreComando ("durata sconosciuta: " + durata + " (nessuno, 1 battito, 2 battiti, 1 misura, 2 misure, alterna)");

            edit.setCountInMode (durata == "1 battito" ? te::Edit::CountIn::oneBeat
                               : durata == "2 battiti" ? te::Edit::CountIn::twoBeat
                               : durata == "1 misura"  ? te::Edit::CountIn::oneBar
                               : durata == "2 misure"  ? te::Edit::CountIn::twoBar
                                                       : te::Edit::CountIn::none);

            return statoMetronomo (edit);
        }
    });

    r.aggiungi ({
        "registra",
        "Registra sulle tracce armate partendo dalla posizione corrente, dopo l'eventuale pre-roll: avvia, ferma, alterna. Le clip "
        "compaiono quando si ferma, con il file audio accanto al progetto. Si ferma anche con trasporto stop. "
        "Con il loop acceso parte dall'inizio della zona e gira finché non la si ferma: l'audio tiene l'ultimo giro completo "
        "(gli altri restano come file _take_N accanto al progetto), il MIDI somma le note di tutti i giri in una clip sulla zona.",
        schema ({ { "azione", "string", "avvia, ferma, alterna", true, { { "enum", { "avvia", "ferma", "alterna" } } } } }),
        true,
        [&s, &base] (const json& a)
        {
            auto& tr = s.edit().getTransport();
            auto azione = a["azione"].get<std::string>();

            if (azione == "alterna")
                azione = tr.isRecording() ? "ferma" : "avvia";

            if (azione == "ferma")
            {
                if (tr.isRecording())
                    tr.stop (false, false);
            }
            else if (azione == "avvia" && ! tr.isRecording())
            {
                if (s.engine.getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr)
                    throw ErroreComando ("nessuna scheda audio aperta");

                controllaArmate (s);

                // Senza la cartella il motore scriverebbe i file nella cartella di lavoro del programma.
                if (! s.file().getParentDirectory().createDirectory())
                    throw ErroreComando ("impossibile creare la cartella " + utf8 (s.file().getParentDirectory().getFullPathName()));

                // In loop il motore divide il file in giri contando dall'inizio della zona: si parte sempre da lì, anche se stava suonando.
                if (tr.looping.get())
                {
                    if (tr.getLoopRange().getLength().inSeconds() < 2.0)
                        throw ErroreComando ("per registrare in loop la zona deve durare almeno 2 secondi");

                    if (tr.isPlaying())
                        tr.stop (false, false);
                }

                if (! baseSuona (s.edit()))
                    base.taci();

                tr.record (false);

                if (! tr.isRecording())
                {
                    base.ripristina();
                    throw ErroreComando ("il motore non ha avviato la registrazione");
                }
            }

            return json { { "in_registrazione", tr.isRecording() }, { "posizione_s", sec (tr.getPosition().inSeconds()) } };
        }
    });

    r.aggiungi ({
        "esporta",
        "Scrive il mix di tutto il brano in WAV o FLAC a 24 bit o in MP3 a 320 kbit/s (con ffmpeg), solo con le tracce che si sentono "
        "(mute e solo valgono sempre). Il formato viene da 'formato' o dall'estensione del percorso. Con 'secco' a true le somma senza plugin né volumi. "
        "'coda_s' aggiunge secondi dopo la fine per lasciar spegnere riverberi e delay: di norma 3 se il progetto ha bus, altrimenti 0. "
        "Senza 'percorso' scrive '<progetto> mix' accanto al progetto. Riporta il picco: 'tagliato' vuol dire che il mix "
        "ha raggiunto 0 dB. Un file esistente si sovrascrive solo con 'sovrascrivi' a true.",
        schema ({ { "percorso", "string", "Percorso assoluto del file (facoltativo)" },
                  { "formato", "string", "wav, flac o mp3 (predefinito: l'estensione del percorso, altrimenti wav)", false, { { "enum", { "wav", "flac", "mp3" } } } },
                  { "secco", "boolean", "true per togliere plugin e volumi (facoltativo)" },
                  { "coda_s", "number", "Secondi in più dopo la fine (facoltativo)", false, { { "minimum", 0 }, { "maximum", 60 } } },
                  { "sovrascrivi", "boolean", "true per sostituire un file esistente (facoltativo)" } }),
        false,
        [&s] (const json& a)
        {
            auto& edit = s.edit();
            auto file = a.contains ("percorso") ? percorso (a, "percorso")
                                                : s.file().getSiblingFile (s.file().getFileNameWithoutExtension() + " mix");

            auto estensione = file.getFileExtension().fromFirstOccurrenceOf (".", false, false).toLowerCase();
            auto formato = a.contains ("formato") ? daUtf8 (a["formato"].get<std::string>()) : estensione;

            if (a.contains ("formato") && formato != "wav" && formato != "flac" && formato != "mp3")
                throw ErroreComando ("formato sconosciuto: " + utf8 (formato) + " (wav, flac o mp3)");

            if (formato != "flac" && formato != "mp3")
                formato = "wav";

            file = file.withFileExtension ("." + formato);

            auto secco = a.value ("secco", false);
            auto coda = a.value ("coda_s", -1.0);

            if (a.contains ("coda_s") && (coda < 0.0 || coda > 60.0))
                throw ErroreComando ("'coda_s' deve essere tra 0 e 60");

            if (coda < 0.0)
            {
                coda = 0.0;

                for (auto* t : te::getAudioTracks (edit))
                    if (numeroBus (*t) >= 0 && ! secco)
                        coda = 3.0;
            }

            if (edit.getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            if (edit.getLength() <= te::TimeDuration())
                throw ErroreComando ("il progetto è vuoto: non c'è niente da esportare");

            if (file.exists() && ! a.value ("sovrascrivi", false))
                throw ErroreComando ("il file esiste già: " + utf8 (file.getFullPathName()) + " (usa 'sovrascrivi' a true)");

            if (! file.getParentDirectory().createDirectory())
                throw ErroreComando ("impossibile creare la cartella " + utf8 (file.getParentDirectory().getFullPathName()));

            // Il render su un file esistente non lo sostituisce e non lo dice. Si passa sempre da un WAV accanto:
            // il file vecchio resta finché il nuovo non è pronto.
            auto wav = file.getSiblingFile (file.getFileNameWithoutExtension() + " temporaneo.wav");
            const juce::ScopeGuard pulizia { [wav] { wav.deleteFile(); } };

            wav.deleteFile();

            if (! renderizza (edit, wav, tracceCheSiSentono (edit), ! secco, ! secco, coda, 24))
                throw ErroreComando ("nessun file scritto: il mix è silenzioso? Controlla mute e solo. " + utf8 (file.getFullPathName()));

            auto picco = piccoDelFile (wav);

            if (formato == "flac")
                wavInFlac (wav, file);
            else if (formato == "mp3")
                wavInMp3 (wav, file);
            else if (! wav.moveFileTo (file))
                throw ErroreComando ("impossibile sostituire " + utf8 (file.getFullPathName()) + ": è aperto da un altro programma o è una clip del progetto?");

            return json { { "file", utf8 (file.getFullPathName()) },
                          { "formato", utf8 (formato) },
                          { "secco", secco },
                          { "durata_s", sec (edit.getLength().inSeconds() + coda) },
                          { "coda_s", coda },
                          { "picco_db", decibel (picco) },
                          { "tagliato", picco >= 0.9999f } };
        }
    });

    r.aggiungi ({
        "analizza",
        "Misura se il mix è troppo forte, senza orecchie: loudness integrata (LUFS, EBU R128), massimi su 3 s e 400 ms, gamma dinamica, picco, picco vero "
        "e campioni tagliati. Fa un render del mix con plugin e volumi e non scrive niente nel progetto: intanto il trasporto si ferma e l'interfaccia non risponde. "
        "Con 'per_traccia' misura anche ogni traccia (dopo il suo fader, senza master e senza bus: è più lento). Con 'file' misura quel file e basta. Riferimenti: le piattaforme di streaming "
        "normalizzano intorno a -14 LUFS e vogliono il picco vero sotto -1 dB; oltre 0 dB il mix taglia.",
        schema ({ { "file", "string", "Percorso assoluto di un file audio da misurare al posto del mix (facoltativo)" },
                  { "per_traccia", "boolean", "true per misurare anche ogni traccia (facoltativo)" } }),
        false,
        [&s] (const json& a)
        {
            if (a.contains ("file"))
            {
                auto file = percorso (a, "file");
                auto misura = misuraFile (file);

                if (! misura.valida)
                    throw ErroreComando ("non riesco a leggere il file audio: " + utf8 (file.getFullPathName()));

                return json { { "file", utf8 (file.getFullPathName()) }, { "misura", statoMisura (misura) } };
            }

            auto& edit = s.edit();

            if (edit.getTransport().isRecording())
                throw ErroreComando ("ferma prima la registrazione");

            if (edit.getLength() <= te::TimeDuration())
                throw ErroreComando ("il progetto è vuoto: non c'è niente da analizzare");

            auto temporaneo = fileTemporaneo();
            const juce::ScopeGuard pulizia { [temporaneo] { temporaneo.deleteFile(); } };

            if (! renderizza (edit, temporaneo, tracceCheSiSentono (edit), true, true, 0.0, 32))
                throw ErroreComando ("il mix è silenzioso: controlla mute e solo");

            json risposta = { { "mix", statoMisura (misuraFile (temporaneo)) } };

            if (a.value ("per_traccia", false))
            {
                json tracce = json::array();
                auto tutte = te::getAllTracks (edit);
                auto siSentono = tracceCheSiSentono (edit);

                for (int i = 0; i < tutte.size(); ++i)
                {
                    auto* t = dynamic_cast<te::AudioTrack*> (tutte[i]);

                    if (t == nullptr || numeroBus (*t) >= 0 || ! siSentono[i])
                        continue;

                    juce::BigInteger sola;
                    for (int k = 0; k < tutte.size(); ++k)
                        sola.setBit (k, k == i || dynamic_cast<te::AudioTrack*> (tutte[k]) == nullptr);

                    temporaneo.deleteFile();

                    json voce = { { "nome", utf8 (t->getName()) } };

                    if (renderizza (edit, temporaneo, sola, true, false, 0.0, 32))
                        voce.update (statoMisura (misuraFile (temporaneo)));
                    else
                        voce["silenziosa"] = true;

                    tracce.push_back (voce);
                }

                risposta["tracce"] = tracce;
            }

            return risposta;
        }
    });
}
