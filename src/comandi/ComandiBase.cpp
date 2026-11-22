#include "ComandiBase.h"
#include "Aiuti.h"
#include "ComandiPlugin.h"
#include "ComandiTracce.h"

namespace
{
    // Nuovo e Apri buttano via il progetto corrente: lo fanno solo se non c'è niente da perdere o se è detto chiaramente.
    void controllaModifiche (Sessione& s, const json& a)
    {
        if (s.edit().hasChangedSinceSaved() && ! (a.contains ("scarta") && a["scarta"].is_boolean() && a["scarta"].get<bool>()))
            throw ErroreComando ("il progetto ha modifiche non salvate: salvalo con progetto_salva oppure ripeti con 'scarta' a true");
    }

    // La zona di loop è quella del motore. Vuota (inizio = fine) vuol dire che non è stata scelta: acceso, il loop prende il brano intero.
    te::TimeRange zonaDelBrano (te::Edit& edit)
    {
        if (edit.getLength().inSeconds() < 0.01)
            throw ErroreComando ("il brano è vuoto: scegli una zona con loop {inizio_s, fine_s}");

        return { te::TimePosition(), te::TimePosition() + edit.getLength() };
    }

    void accendiLoop (te::Edit& edit)
    {
        auto& tr = edit.getTransport();
        if (tr.getLoopRange().getLength().inSeconds() < 0.001)
            tr.setLoopRange (zonaDelBrano (edit));

        tr.looping = true;
    }

    void impostaLoop (te::Edit& edit, const json& l)
    {
        auto& tr = edit.getTransport();
        auto testo = l.is_string() ? l.get<std::string>() : std::string();

        if (l.is_object())
        {
            auto inizio = l.value ("inizio_s", 0.0), fine = l.value ("fine_s", 0.0);
            if (inizio < 0.0 || fine <= inizio)
                throw ErroreComando ("il loop deve avere inizio_s da 0 in su e fine_s maggiore di inizio_s");

            tr.setLoopRange ({ te::TimePosition::fromSeconds (inizio), te::TimePosition::fromSeconds (fine) });
            tr.looping = true;
        }
        else if (testo == "brano")
        {
            tr.setLoopRange (zonaDelBrano (edit));
            tr.looping = true;
        }
        else if (testo == "togli_zona")
        {
            if (tr.looping.get() && edit.getLength().inSeconds() >= 0.01)
                tr.setLoopRange (zonaDelBrano (edit));
            else
            {
                tr.setLoopRange ({});
                tr.looping = false;
            }
        }
        else if (l.is_boolean() || testo == "alterna")
        {
            auto acceso = l.is_boolean() ? l.get<bool>() : ! tr.looping.get();

            if (acceso)
                accendiLoop (edit);
            else
                tr.looping = false;
        }
        else
        {
            throw ErroreComando ("'loop' deve essere {inizio_s, fine_s}, \"brano\", \"togli_zona\", \"alterna\", true o false");
        }
    }

    juce::String nomeTraccia (const json& args)
    {
        auto nome = daUtf8 (args.at ("nome").get<std::string>()).trim();
        if (nome.isEmpty())
            throw ErroreComando ("il nome della traccia non può essere vuoto");
        return nome;
    }

    // Il motore accetta qualunque stringa, e un metro assurdo (0/0) corrompe la posizione del trasporto.
    juce::String metroValido (const std::string& testo)
    {
        auto metro = daUtf8 (testo).trim();
        auto num = metro.upToFirstOccurrenceOf ("/", false, false);
        auto den = metro.fromFirstOccurrenceOf ("/", false, false);

        auto soloCifre = [] (const juce::String& s)
        {
            return s.isNotEmpty() && s.length() <= 3 && s.containsOnly ("0123456789");
        };

        if (soloCifre (num) && soloCifre (den))
        {
            auto n = num.getIntValue(), d = den.getIntValue();
            bool denominatoreValido = d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32;

            if (n >= 1 && n <= 99 && denominatoreValido)
                return juce::String (n) + "/" + juce::String (d);
        }

        throw ErroreComando ("metro non valido: '" + testo
                             + "' (numeratore da 1 a 99, denominatore 1, 2, 4, 8, 16 o 32)");
    }

    // ---- progetto_da_cartella ----
    struct FileStem
    {
        juce::File file;
        juce::String strumento;
        bool audio = true;
    };

    // "Dove finisce il cielo (Bass).wav" -> "BASS"; dal 17/11/2026 Suno scrive "Northern Line (Remastered) - Bass.wav" -> "BASS".
    // Senza parentesi in fondo né " - " resta il nome del file, sempre in maiuscolo.
    juce::String strumentoDalNome (const juce::File& f)
    {
        auto nome = f.getFileNameWithoutExtension().trim();

        if (nome.endsWithChar (')') && nome.containsChar ('('))
            nome = nome.dropLastCharacters (1).fromLastOccurrenceOf ("(", false, false).trim();
        else if (nome.contains (" - "))
            nome = nome.fromLastOccurrenceOf (" - ", false, false).trim();

        return nome.toUpperCase();
    }

    std::vector<FileStem> stemDellaCartella (const juce::File& cartella, juce::StringArray& saltati)
    {
        std::vector<FileStem> stem;

        for (auto& f : cartella.findChildFiles (juce::File::findFiles, false))
        {
            if (f.hasFileExtension ("wav;wave;aif;aiff;flac;ogg;mp3"))
                stem.push_back ({ f, strumentoDalNome (f), true });
            else if (f.hasFileExtension ("mid;midi"))
                stem.push_back ({ f, strumentoDalNome (f), false });
            else
                saltati.add (f.getFileName());
        }

        // Stesso strumento vicino: prima l'audio, poi il suo MIDI.
        std::sort (stem.begin(), stem.end(), [] (const FileStem& a, const FileStem& b)
        {
            auto confronto = a.strumento.compareNatural (b.strumento);
            return confronto != 0 ? confronto < 0 : (a.audio && ! b.audio);
        });

        return stem;
    }

    // "✒️Dove finisce il cielo Stems (1)" -> "Dove finisce il cielo"
    juce::String nomeProgettoDaCartella (const juce::File& cartella)
    {
        auto nome = cartella.getFileName();
        auto fine = nome.lastIndexOfIgnoreCase (" Stems");

        if (fine > 0)
            nome = nome.substring (0, fine);

        while (nome.isNotEmpty() && ! juce::CharacterFunctions::isLetterOrDigit (nome[0]))
            nome = nome.substring (1);

        while (nome.isNotEmpty() && ! juce::CharacterFunctions::isLetterOrDigit (nome.getLastCharacter()) && ! nome.endsWithChar (')'))
            nome = nome.dropLastCharacters (1);

        nome = juce::File::createLegalFileName (nome);
        return nome.isNotEmpty() ? nome : juce::String ("Stems");
    }

    bool leggiMidi (const juce::File& f, juce::MidiFile& midi)
    {
        juce::FileInputStream flusso (f);
        return flusso.openedOk() && midi.readFrom (flusso);
    }

    // Il tempo mediano del file: i MIDI trascritti da un brano hanno centinaia di piccoli cambi di tempo.
    double tempoMediano (const juce::MidiFile& midi, double& minimo, double& massimo)
    {
        juce::MidiMessageSequence eventi;
        midi.findAllTempoEvents (eventi);

        std::vector<double> bpm;
        for (auto* e : eventi)
            if (e->message.getTempoSecondsPerQuarterNote() > 0.0)
                bpm.push_back (60.0 / e->message.getTempoSecondsPerQuarterNote());

        if (bpm.empty())
            return 0.0;

        std::sort (bpm.begin(), bpm.end());
        minimo = bpm.front();
        massimo = bpm.back();
        return bpm[bpm.size() / 2];
    }

    // Le note si leggono in secondi e si riportano sul tempo del progetto: restano al loro istante anche se il file cambia tempo.
    int importaMidi (te::AudioTrack& traccia, const juce::File& f, juce::MidiFile& midi)
    {
        auto& ts = traccia.edit.tempoSequence;
        midi.convertTimestampTicksToSeconds();

        struct Nota { int altezza; double inizio, fine; int velocita; };
        std::vector<Nota> note;
        auto ultima = 0.0;

        for (int i = 0; i < midi.getNumTracks(); ++i)
        {
            juce::MidiMessageSequence sequenza (*midi.getTrack (i));
            sequenza.updateMatchedPairs();

            for (auto* e : sequenza)
                if (e->message.isNoteOn())
                {
                    auto inizio = e->message.getTimeStamp();
                    auto fine = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() : inizio + 0.1;
                    note.push_back ({ e->message.getNoteNumber(), inizio, fine, e->message.getVelocity() });
                    ultima = juce::jmax (ultima, fine);
                }
        }

        // La clip arriva alla fine della misura dell'ultima nota; un file vuoto ha comunque la sua misura.
        auto fineClip = ts.toTime (te::tempo::BarsAndBeats { (int) std::floor (ts.toBarsAndBeats (te::TimePosition::fromSeconds (ultima)).getTotalBars()) + 1 });
        auto clip = traccia.insertMIDIClip (f.getFileNameWithoutExtension(), { te::TimePosition(), fineClip }, nullptr);

        if (clip == nullptr)
            throw ErroreComando ("impossibile creare la clip di " + utf8 (f.getFileName()));

        auto& sequenza = clip->getSequence();

        for (auto& n : note)
        {
            auto inizio = ts.toBeats (te::TimePosition::fromSeconds (n.inizio));
            auto fine = ts.toBeats (te::TimePosition::fromSeconds (n.fine));
            sequenza.addNote (n.altezza, inizio, juce::jmax (te::BeatDuration::fromBeats (0.01), fine - inizio), n.velocita, 0, nullptr);
        }

        return (int) note.size();
    }

    json statoTraccia (te::AudioTrack& t, int numero)
    {
        json clip = json::array();
        int numeroClip = 1;

        for (auto* c : t.getClips())
        {
            json jc = {
                { "numero", numeroClip++ },
                { "nome", utf8 (c->getName()) },
                { "inizio_s", sec (c->getPosition().getStart().inSeconds()) },
                { "durata_s", sec (c->getPosition().getLength().inSeconds()) },
            };

            if (auto* a = dynamic_cast<te::AudioClipBase*> (c))
                jc["file"] = utf8 (a->getAudioFile().getFile().getFullPathName());

            if (auto* m = dynamic_cast<te::MidiClip*> (c))
                jc["note"] = m->getSequence().getNumNotes();

            clip.push_back (jc);
        }

        json j = {
            { "numero", numero },
            { "nome", utf8 (t.getName()) },
            { "tipo", tipoTraccia (t) },
            { "colore", nomeColore (t.getColour()).empty() ? std::string ("nessuno") : nomeColore (t.getColour()) },
            { "muto", t.isMuted (false) },
            { "solo", t.isSolo (false) },
            { "armata", ingressoArmato (t) != nullptr },
            { "ingresso", utf8 (ingressoDellaTraccia (t)) },
            { "plugin", pluginDellaCatena (t.pluginList) },
            { "clip", clip },
        };

        // Solo se ci sono: 'stato' lo legge anche chi non si interessa al mix.
        if (auto invii = statoInvii (t); ! invii.empty())
            j["invii"] = invii;

        if (auto automazione = automazioneDellaCatena (t.pluginList); ! automazione.empty())
            j["automazione"] = automazione;

        return j;
    }

    json stato (Sessione& s)
    {
        auto& edit = s.edit();
        auto& tr = edit.getTransport();
        auto& ts = edit.tempoSequence;
        auto& metro = *ts.getTimeSig (0);
        auto loop = tr.getLoopRange();

        json audio = { { "aperto", false } };
        auto& dm = s.engine.getDeviceManager().deviceManager;
        if (auto* d = dm.getCurrentAudioDevice())
        {
            auto ms = [d] (int campioni) { return std::round (campioni * 10000.0 / d->getCurrentSampleRate()) / 10.0; };
            auto* contesto = edit.getCurrentPlaybackContext();

            // Quello che dichiara il driver, più il ritardo dei plugin. La clip registrata viene già rimessa al suo posto dal motore.
            audio = {
                { "aperto", true },
                { "tipo", utf8 (dm.getCurrentAudioDeviceType()) },
                { "dispositivo", utf8 (d->getName()) },
                { "frequenza_hz", d->getCurrentSampleRate() },
                { "buffer_campioni", d->getCurrentBufferSizeSamples() },
                { "latenza", {
                    { "ingresso_ms", ms (d->getInputLatencyInSamples()) },
                    { "uscita_ms", ms (d->getOutputLatencyInSamples()) },
                    { "andata_e_ritorno_ms", ms (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) },
                    { "plugin_ms", ms (contesto != nullptr ? contesto->getLatencySamples() : 0) },
                } },
            };
        }

        json tracce = json::array();
        int n = 1;
        for (auto* t : te::getAudioTracks (edit))
        {
            auto voce = statoTraccia (*t, n++);
            voce["selezionata"] = t == s.selezionata();
            tracce.push_back (voce);
        }

        auto master = statoVolume (*edit.getMasterVolumePlugin());
        master["plugin"] = pluginDellaCatena (edit.getMasterPluginList());

        return {
            { "progetto", {
                { "nome", utf8 (s.file().getFileNameWithoutExtension()) },
                { "file", utf8 (s.file().getFullPathName()) },
                { "esiste_su_disco", s.file().existsAsFile() },
                { "modifiche_non_salvate", edit.hasChangedSinceSaved() },
            } },
            { "tempo", {
                { "bpm", std::round (ts.getTempo (0)->getBpm() * 100.0) / 100.0 },
                { "metro", utf8 (metro.getStringTimeSig()) },
            } },
            { "trasporto", {
                { "in_riproduzione", tr.isPlaying() },
                { "in_registrazione", tr.isRecording() },
                { "base_suona_in_registrazione", baseSuona (edit) },
                { "posizione_s", sec (tr.getPosition().inSeconds()) },
                { "loop", { { "attivo", tr.looping.get() },
                            { "inizio_s", sec (loop.getStart().inSeconds()) },
                            { "fine_s", sec (loop.getEnd().inSeconds()) } } },
            } },
            { "metronomo", statoMetronomo (edit) },
            { "durata_s", sec (edit.getLength().inSeconds()) },
            { "traccia_selezionata", te::getAudioTracks (edit).indexOf (s.selezionata()) + 1 },
            { "tracce", tracce },
            { "master", master },
            { "audio", audio },
        };
    }
}

void registraComandiBase (Registro& r, Sessione& s)
{
    r.aggiungi ({
        "stato",
        "Fotografia completa del progetto aperto: file, tempo, trasporto, tracce con le loro clip e i loro plugin, "
        "dispositivo audio. "
        "Chiamalo prima di agire se non sei sicuro dello stato attuale.",
        schema ({}),
        false,
        [&s] (const json&) { return stato (s); }
    });

    r.aggiungi ({
        "progetto_nuovo",
        "Chiude il progetto corrente e ne crea uno vuoto. Senza 'percorso' lo chiama "
        "'Senza titolo N' in Documenti\\Essenza\\Progetti. Il file viene scritto solo con progetto_salva. "
        "Se ci sono modifiche non salvate rifiuta, a meno che 'scarta' sia true: chiedi prima all'utente.",
        schema ({ { "percorso", "string", "Percorso assoluto del nuovo file .essenza (facoltativo)" },
                  { "scarta", "boolean", "true per perdere le modifiche non salvate (facoltativo)" } }),
        false,
        [&s] (const json& a)
        {
            controllaModifiche (s, a);
            s.nuovo (a.contains ("percorso") ? percorso (a, "percorso") : s.prossimoNomeLibero());
            return stato (s);
        }
    });

    r.aggiungi ({
        "progetto_da_cartella",
        "Crea e salva un progetto dagli stem di una cartella, in un colpo solo: basta il percorso, non serve guardare i file. Una traccia "
        "per ogni file, tipo dall'estensione (WAV, AIFF, FLAC, OGG, MP3 audio; MID MIDI), tutti da 0. La traccia prende in maiuscolo il nome tra "
        "le ultime parentesi o dopo l'ultimo ' - ', 'BASS' e 'BASS MIDI'. Il tempo viene dal primo MIDI (mediana se varia), e le note restano ai secondi scritti nel file. "
        "I file restano dove sono. Sul master mette Essenza Limiter (preset Sicurezza, tetto -0,3 dBFS); gli altri effetti dipendono dal brano. "
        "Non sovrascrive mai un progetto: se il nome c'è già aggiunge un numero. "
        "Se ci sono modifiche non salvate rifiuta, a meno che 'scarta' sia true.",
        schema ({ { "cartella", "string", "Percorso assoluto della cartella degli stem", true },
                  { "scarta", "boolean", "true per perdere le modifiche non salvate (facoltativo)" } }),
        false,
        [&s, &r] (const json& a)
        {
            controllaModifiche (s, a);

            auto cartella = percorso (a, "cartella");
            if (! cartella.isDirectory())
                throw ErroreComando ("la cartella non esiste: " + utf8 (cartella.getFullPathName()));

            juce::StringArray saltati;
            auto stem = stemDellaCartella (cartella, saltati);

            // Prima di toccare il progetto aperto: se non c'è niente da importare, resta com'è.
            if (stem.empty())
                throw ErroreComando ("nessun file audio o MIDI in " + utf8 (cartella.getFullPathName()));

            auto file = Sessione::cartellaProgetti().getNonexistentChildFile (nomeProgettoDaCartella (cartella), ".essenza");
            s.nuovo (file);

            auto& edit = s.edit();
            auto bpm = 0.0, minimo = 0.0, massimo = 0.0;
            juce::String origineTempo;

            // Il tempo prima delle clip: le note MIDI si posano su di lui.
            for (auto& st : stem)
            {
                juce::MidiFile midi;
                if (! st.audio && leggiMidi (st.file, midi))
                    if (bpm = tempoMediano (midi, minimo, massimo); bpm > 0.0)
                    {
                        origineTempo = st.file.getFileName();
                        edit.tempoSequence.getTempo (0)->setBpm (juce::jlimit (20.0, 400.0, std::round (bpm * 10.0) / 10.0));
                        break;
                    }
            }

            json tracce = json::array();
            auto primaLibera = true;

            for (auto& st : stem)
            {
                te::AudioFile audioFile (s.engine, st.file);
                juce::MidiFile midi;

                if (st.audio ? ! audioFile.isValid() : ! leggiMidi (st.file, midi))
                {
                    saltati.add (st.file.getFileName());
                    continue;
                }

                // Il motore crea un progetto con una traccia già pronta: la prima la usa lei.
                te::AudioTrack* traccia = primaLibera ? te::getAudioTracks (edit).getFirst() : nullptr;
                te::AudioTrack::Ptr nuova;

                if (traccia == nullptr)
                {
                    nuova = edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr);
                    traccia = nuova.get();
                }

                primaLibera = false;
                traccia->setName (st.audio ? st.strumento : st.strumento + " MIDI");

                json voce = { { "numero", te::getAudioTracks (edit).indexOf (traccia) + 1 }, { "nome", utf8 (traccia->getName()) },
                              { "tipo", st.audio ? "audio" : "midi" } };

                if (st.audio)
                {
                    auto clip = traccia->insertWaveClip (st.file.getFileNameWithoutExtension(), st.file,
                                                         { { te::TimePosition(), te::TimeDuration::fromSeconds (audioFile.getLength()) }, {} }, false);
                    if (clip == nullptr)
                        throw ErroreComando ("impossibile creare la clip di " + utf8 (st.file.getFileName()));
                }
                else
                {
                    voce["note"] = importaMidi (*traccia, st.file, midi);
                }

                tracce.push_back (voce);
            }

            if (tracce.empty())
                throw ErroreComando ("nessun file leggibile in " + utf8 (cartella.getFullPathName()));

            // Il limiter di sicurezza sul master: i suoi valori predefiniti sono il preset Sicurezza.
            json avvisi = json::array();
            try
            {
                r.trova ("plugin_inserisci")->esegui ({ { "traccia", "master" }, { "plugin", "Essenza Limiter" } });
            }
            catch (const ErroreComando& e)
            {
                avvisi.push_back (std::string ("limiter sul master: ") + e.what());
            }

            s.salva();
            edit.getUndoManager().clearUndoHistory();   // annullare non deve svuotare il progetto appena creato

            json risposta = { { "progetto", utf8 (s.file().getFileNameWithoutExtension()) }, { "file", utf8 (s.file().getFullPathName()) },
                              { "bpm", edit.tempoSequence.getTempo (0)->getBpm() }, { "tracce", tracce } };

            if (origineTempo.isNotEmpty() && massimo - minimo > 0.5)
                risposta["tempo_del_midi"] = { { "minimo", std::round (minimo * 10.0) / 10.0 }, { "massimo", std::round (massimo * 10.0) / 10.0 } };

            if (saltati.size() > 0)
            {
                json nomi = json::array();
                for (auto& n : saltati)
                    nomi.push_back (utf8 (n));
                risposta["saltati"] = nomi;
            }

            if (! avvisi.empty())
                risposta["avvisi"] = avvisi;

            return risposta;
        }
    });

    r.aggiungi ({
        "progetto_da_modello",
        "Crea e salva un progetto nuovo da un modello in Documenti\\Essenza\\Modelli\\<nome>.json: tracce con nome, ingresso, monitor e plugin. Il progetto si "
        "chiama come dice il modello seguito dalla data (es. 'Sessione 2026-11-08') in Documenti\\Essenza\\Progetti, senza mai sovrascrivere. "
        "Un ingresso o un plugin che manca (tastiera staccata, plugin non trovato) non ferma la creazione: finisce negli avvisi. "
        "Alcuni strumenti di terzi finiscono di caricarsi dopo e il progetto risulta di nuovo modificato: richiama progetto_salva dopo un paio di secondi. "
        "Se ci sono modifiche non salvate rifiuta, a meno che 'scarta' sia true: chiedi prima all'utente.",
        schema ({ { "modello", "string", "Nome del modello senza estensione (predefinito \"standard\")" },
                  { "scarta", "boolean", "true per perdere le modifiche non salvate (facoltativo)" } }),
        false,
        [&s, &r] (const json& a)
        {
            controllaModifiche (s, a);

            // Il modello si legge tutto prima di toccare il progetto aperto: se è sbagliato, resta com'è.
            auto cartella = Sessione::cartellaDati ("Modelli", juce::File (ESSENZA_CARTELLA_MODELLI));
            auto nomeModello = daUtf8 (a.value ("modello", std::string ("standard"))).trim();
            auto file = cartella.getChildFile (nomeModello + ".json");

            if (! file.existsAsFile())
            {
                juce::StringArray nomi;
                for (auto& f : cartella.findChildFiles (juce::File::findFiles, false, "*.json"))
                    nomi.add (f.getFileNameWithoutExtension());

                throw ErroreComando ("non c'è il modello '" + utf8 (nomeModello) + "'. Modelli: " + utf8 (nomi.joinIntoString (", ")));
            }

            auto modello = json::parse (file.loadFileAsString().toStdString(), nullptr, false);
            if (! modello.is_object() || ! modello.contains ("tracce") || ! modello["tracce"].is_array() || modello["tracce"].empty())
                throw ErroreComando ("il modello " + utf8 (file.getFullPathName()) + " non è valido: serve un elenco 'tracce'");

            for (auto& t : modello["tracce"])
                if (! t.is_object() || ! t.contains ("nome") || ! t["nome"].is_string())
                    throw ErroreComando ("nel modello ogni traccia deve avere un 'nome'");

            auto base = daUtf8 (modello.value ("progetto", std::string ("Sessione"))).trim();
            auto progetto = Sessione::cartellaProgetti().getNonexistentChildFile (base + " " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d"), ".essenza");
            s.nuovo (progetto);

            auto& edit = s.edit();
            json tracce = json::array(), avvisi = json::array();
            auto prima = true;

            // Ogni pezzo passa dagli stessi comandi che userebbe Fabio: le regole (tipo di traccia, strumenti, monitor) restano quelle.
            auto prova = [&r, &avvisi] (const std::string& comando, const json& argomenti, const std::string& cosa)
            {
                try
                {
                    r.trova (comando)->esegui (argomenti);
                    return true;
                }
                catch (const ErroreComando& e)
                {
                    avvisi.push_back (cosa + ": " + e.what());
                    return false;
                }
            };

            for (auto& voce : modello["tracce"])
            {
                // Il motore crea un progetto con una traccia già pronta: la prima la usa lei.
                te::AudioTrack* traccia = prima ? te::getAudioTracks (edit).getFirst() : nullptr;
                te::AudioTrack::Ptr nuova;

                if (traccia == nullptr)
                {
                    nuova = edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr);
                    traccia = nuova.get();
                }

                prima = false;
                auto nome = voce["nome"].get<std::string>();
                traccia->setName (daUtf8 (nome));
                auto numero = te::getAudioTracks (edit).indexOf (traccia) + 1;

                // Prima lo strumento: decide che la traccia è MIDI, e allora può ricevere una tastiera.
                for (auto& p : voce.value ("plugin", json::array()))
                    if (p.is_string())
                        prova ("plugin_inserisci", { { "traccia", numero }, { "plugin", p } }, nome + ", plugin " + p.get<std::string>());

                if (voce.contains ("ingresso"))
                {
                    json argomenti = { { "traccia", numero }, { "ingresso", voce["ingresso"] } };
                    if (voce.value ("monitor", false))
                        argomenti["monitor"] = true;

                    prova ("traccia_ingresso", argomenti, nome + ", ingresso " + voce["ingresso"].dump());
                }

                tracce.push_back (statoTraccia (*traccia, numero));
            }

            if (auto* t = te::getAudioTracks (edit).getFirst())
                s.seleziona (*t);

            s.salva();
            edit.getUndoManager().clearUndoHistory();   // annullare non deve svuotare il progetto appena creato

            json risposta = { { "progetto", utf8 (s.file().getFileNameWithoutExtension()) }, { "file", utf8 (s.file().getFullPathName()) },
                              { "modello", utf8 (nomeModello) }, { "tracce", tracce } };
            if (! avvisi.empty())
                risposta["avvisi"] = avvisi;

            return risposta;
        }
    });

    r.aggiungi ({
        "progetto_apri",
        "Apre un progetto .essenza esistente al posto di quello corrente. "
        "Se ci sono modifiche non salvate rifiuta, a meno che 'scarta' sia true: chiedi prima all'utente.",
        schema ({ { "percorso", "string", "Percorso assoluto del file .essenza", true },
                  { "scarta", "boolean", "true per perdere le modifiche non salvate (facoltativo)" } }),
        false,
        [&s] (const json& a)
        {
            controllaModifiche (s, a);
            s.apri (percorso (a, "percorso"));
            return stato (s);
        }
    });

    r.aggiungi ({
        "progetto_salva",
        "Salva il progetto. Con 'percorso' lo salva con un nuovo nome (e da lì in poi lavora su quello).",
        schema ({ { "percorso", "string", "Percorso assoluto per 'salva con nome' (facoltativo)" } }),
        true,
        [&s] (const json& a)
        {
            s.salva (a.contains ("percorso") ? percorso (a, "percorso") : juce::File());
            return json { { "salvato", utf8 (s.file().getFullPathName()) } };
        }
    });

    r.aggiungi ({
        "traccia_aggiungi",
        "Aggiunge una traccia vuota in fondo. Diventa audio o MIDI con la prima clip o il primo strumento che riceve, "
        "e torna libera quando è di nuovo vuota.",
        schema ({ { "nome", "string", "Nome della traccia (facoltativo)" } }),
        false,
        [&s] (const json& a)
        {
            auto& edit = s.edit();
            auto nome = a.contains ("nome") ? nomeTraccia (a) : juce::String();

            auto t = edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr);
            if (t == nullptr)
                throw ErroreComando ("impossibile creare la traccia");

            auto numero = te::getAudioTracks (edit).indexOf (t.get()) + 1;
            t->setName (nome.isNotEmpty() ? nome : "Traccia " + juce::String (numero));

            return statoTraccia (*t, numero);
        }
    });

    r.aggiungi ({
        "traccia_rimuovi",
        "Elimina una traccia con tutte le sue clip. 'traccia' può essere anche un elenco: un solo passo di annulla per tutte.",
        schema ({ { "traccia", "", "Numero (da 1) o nome della traccia, oppure un elenco di numeri e nomi", true,
                    { { "type", { "integer", "string", "array" } } } } }),
        false,
        [&s] (const json& a)
        {
            // Prima si trovano tutte: i numeri valgono per l'elenco di adesso, prima che le eliminazioni lo facciano scorrere.
            std::vector<te::AudioTrack*> tracce;
            for (auto& rif : a["traccia"].is_array() ? a["traccia"] : json::array ({ a["traccia"] }))
                if (auto* t = &trovaTraccia (s, rif); std::find (tracce.begin(), tracce.end(), t) == tracce.end())
                    tracce.push_back (t);

            if (tracce.empty())
                throw ErroreComando ("l'elenco delle tracce è vuoto");

            json rimosse = json::array();

            for (auto* t : tracce)
            {
                rimosse.push_back (utf8 (t->getName()));

                // Un bus che se ne va si porta dietro gli invii che gli arrivavano.
                if (auto bus = numeroBus (*t); bus >= 0)
                    for (auto* altra : te::getAudioTracks (s.edit()))
                        for (auto* p : altra->pluginList.getPlugins())
                            if (auto* invio = dynamic_cast<te::AuxSendPlugin*> (p); invio != nullptr && invio->getBusNumber() == bus)
                                invio->deleteFromParent();

                s.edit().deleteTrack (t);
            }

            return rimosse.size() == 1 ? json { { "rimossa", rimosse[0] } } : json { { "rimosse", rimosse } };
        }
    });

    r.aggiungi ({
        "traccia_rinomina",
        "Cambia il nome di una traccia.",
        schema ({ { "traccia", "", "Numero (da 1) o nome attuale della traccia", true, { { "type", { "integer", "string" } } } },
                  { "nome", "string", "Nuovo nome", true } }),
        false,
        [&s] (const json& a)
        {
            auto& t = trovaTraccia (s, a["traccia"]);
            t.setName (nomeTraccia (a));
            return statoTraccia (t, te::getAudioTracks (s.edit()).indexOf (&t) + 1);
        }
    });

    r.aggiungi ({
        "trasporto",
        "Controlla la riproduzione: play, stop, alterna (play/stop), inizio (torna a 0), vai (a 'posizione_s'). "
        "Con 'loop' governa il ciclo, in ascolto e in registrazione: {inizio_s, fine_s} sceglie la zona e lo accende; \"brano\" mette la zona "
        "sul brano intero (da 0 alla fine dell'ultima clip) e lo accende; true lo accende sulla zona che c'è, o sul brano intero se non ne è "
        "stata scelta una; false lo spegne e la zona resta; \"alterna\" accende o spegne; \"togli_zona\" toglie la zona (acceso, passa al brano intero). "
        "Registrando con il loop acceso si parte sempre dall'inizio della zona (dopo l'eventuale pre-roll), e la zona deve durare almeno 2 s.",
        schema ({ { "azione", "string", "play, stop, alterna, inizio, vai", false,
                    { { "enum", { "play", "stop", "alterna", "inizio", "vai" } } } },
                  { "posizione_s", "number", "Posizione in secondi (per 'vai')", false, { { "minimum", 0 } } },
                  { "loop", "", "{inizio_s, fine_s}, \"brano\", \"togli_zona\", \"alterna\", true o false", false,
                    { { "type", { "object", "boolean", "string" } } } } }),
        true,
        [&s] (const json& a)
        {
            auto& tr = s.edit().getTransport();
            auto azione = a.value ("azione", std::string());

            if (a.contains ("loop"))
                impostaLoop (s.edit(), a["loop"]);

            if (azione == "alterna")
                azione = tr.isPlaying() ? "stop" : "play";

            if (azione == "play")         tr.play (false);
            else if (azione == "stop")    tr.stop (false, false);
            else if (azione == "inizio")  tr.setPosition (te::TimePosition());
            else if (azione == "vai")
            {
                if (! a.contains ("posizione_s"))
                    throw ErroreComando ("'vai' richiede posizione_s");
                tr.setPosition (te::TimePosition::fromSeconds (a["posizione_s"].get<double>()));
            }
            else if (! azione.empty())
                throw ErroreComando ("azione sconosciuta: " + azione);

            return stato (s)["trasporto"];
        }
    });

    r.aggiungi ({
        "tempo_imposta",
        "Imposta il tempo (bpm) e/o il metro (es. \"4/4\", \"3/4\", \"6/8\") all'inizio del brano.",
        schema ({ { "bpm", "number", "Battiti al minuto", false, { { "minimum", 20 }, { "maximum", 400 } } },
                  { "metro", "string", "Metro nella forma numeratore/denominatore: numeratore da 1 a 99, denominatore 1, 2, 4, 8, 16 o 32",
                    false, { { "pattern", "^[0-9]+/[0-9]+$" } } } }),
        true,
        [&s] (const json& a)
        {
            auto& ts = s.edit().tempoSequence;

            // Prima si controlla tutto: con un parametro sbagliato non si applica nemmeno l'altro.
            auto bpm = a.value ("bpm", 0.0);
            if (a.contains ("bpm") && (bpm < 20 || bpm > 400))
                throw ErroreComando ("bpm fuori dall'intervallo 20-400");

            auto metro = a.contains ("metro") ? metroValido (a["metro"].get<std::string>()) : juce::String();

            if (a.contains ("bpm"))
                ts.getTempo (0)->setBpm (bpm);

            if (metro.isNotEmpty())
                ts.getTimeSig (0)->setStringTimeSig (metro);

            return stato (s)["tempo"];
        }
    });

    r.aggiungi ({
        "audio_importa",
        "Importa un file audio (WAV, AIFF, FLAC, OGG, MP3) come clip. Senza 'traccia' crea una traccia nuova "
        "con il nome del file; una traccia indicata deve essere audio o vuota. La clip parte da 'posizione_s' "
        "(predefinito 0) e dura quanto il file.",
        schema ({ { "percorso", "string", "Percorso assoluto del file audio", true },
                  { "traccia", "", "Numero (da 1) o nome di una traccia esistente (facoltativo)", false,
                    { { "type", { "integer", "string" } } } },
                  { "posizione_s", "number", "Inizio della clip in secondi (predefinito 0)", false, { { "minimum", 0 } } } }),
        false,
        [&s] (const json& a)
        {
            auto file = percorso (a, "percorso");
            if (! file.existsAsFile())
                throw ErroreComando ("il file non esiste: " + utf8 (file.getFullPathName()));

            te::AudioFile audioFile (s.engine, file);
            if (! audioFile.isValid())
                throw ErroreComando ("formato audio non riconosciuto: " + utf8 (file.getFileName()));

            auto& edit = s.edit();
            te::AudioTrack* traccia = nullptr;

            if (a.contains ("traccia"))
            {
                traccia = &trovaTraccia (s, a["traccia"]);
                richiediTipo (*traccia, "audio");
            }
            else
            {
                auto t = edit.insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr);
                t->setName (file.getFileNameWithoutExtension());
                traccia = t.get();
            }

            auto inizio = te::TimePosition::fromSeconds (a.value ("posizione_s", 0.0));
            auto durata = te::TimeDuration::fromSeconds (audioFile.getLength());

            auto clip = traccia->insertWaveClip (file.getFileNameWithoutExtension(), file,
                                                 { { inizio, durata }, {} }, false);
            if (clip == nullptr)
                throw ErroreComando ("impossibile creare la clip");

            auto numero = te::getAudioTracks (edit).indexOf (traccia) + 1;
            return json {
                { "traccia", statoTraccia (*traccia, numero) },
                { "file", { { "canali", audioFile.getNumChannels() },
                            { "frequenza_hz", audioFile.getSampleRate() },
                            { "durata_s", sec (audioFile.getLength()) } } },
            };
        }
    });
}
