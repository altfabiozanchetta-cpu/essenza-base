#include "MappeMidi.h"
#include "../comandi/Aiuti.h"

namespace
{
    bool contieneValore (const json& j)
    {
        if (j.is_string())
            return j.get<std::string>() == "$valore";

        if (j.is_structured())
            for (auto& v : j)
                if (contieneValore (v))
                    return true;

        return false;
    }

    json sostituisciValore (json j, double valore)
    {
        if (j.is_string() && j.get<std::string>() == "$valore")
            return valore;

        if (j.is_structured())
            for (auto& v : j)
                v = sostituisciValore (v, valore);

        return j;
    }

    // Il numero del controllo e il suo valore da 0 a 1; numero -1 se il messaggio non è una regola possibile.
    struct Controllo
    {
        std::string tipo;
        int numero = -1;
        double valore = 0.0;
    };

    Controllo leggiControllo (const juce::MidiMessage& m)
    {
        if (m.isNoteOn())        return { "nota", m.getNoteNumber(), m.getVelocity() / 127.0 };
        if (m.isController())    return { "cc", m.getControllerNumber(), m.getControllerValue() / 127.0 };
        if (m.isProgramChange()) return { "programma", m.getProgramChangeNumber(), 1.0 };
        return {};
    }

    int canaleDi (const json& voce)    { return voce.value ("canale", 1); }
}

//==============================================================================
void MappeMidi::Ascoltatore::handleIncomingMidiMessage (const juce::MidiMessage& m, te::MPESourceID)
{
    if (leggiControllo (m).numero < 0)
        return;

    juce::MessageManager::callAsync ([self = juce::WeakReference<MappeMidi> (&mappe), d = dispositivo, m]
    {
        if (self != nullptr)
            self->ricevi (d, m);
    });
}

//==============================================================================
MappeMidi::MappeMidi (Registro& r, Sessione& s, juce::File c) : registro (r), sessione (s), cartella (std::move (c))
{
    creaTastieraSchermo();
    timerCallback();
    startTimerHz (5);
}

MappeMidi::~MappeMidi()
{
    stopTimer();
    spegniTutto();

    if (auto* contesto = sessione.edit().getTransport().getCurrentPlaybackContext())
        for (auto* ingresso : contesto->getAllInputs())
        {
            auto v = ascoltatori.find (ingresso->getInputDevice().getName());
            if (v != ascoltatori.end())
                ingresso->removeConsumer (v->second.get());
        }
}

void MappeMidi::carica()
{
    spegniTutto();
    mappe.clear();
    errori.clear();

    for (auto& f : cartella.findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        try
        {
            auto dati = json::parse (f.loadFileAsString().toStdString());
            controlla (dati);
            mappe.push_back ({ f, dati });
        }
        catch (const std::exception& e)
        {
            errori.add (f.getFileName() + ": " + daUtf8 (e.what()));
        }
    }
}

void MappeMidi::controlla (const json& m) const
{
    if (! m.is_object() || ! m.contains ("dispositivo") || ! m["dispositivo"].is_string())
        throw ErroreComando ("la mappa deve avere 'dispositivo': il nome esatto della porta MIDI");

    auto controllaVoce = [] (const json& v, std::initializer_list<const char*> tipi)
    {
        if (! v.is_object() || ! v.contains ("tipo") || ! v["tipo"].is_string() || ! v.contains ("numero") || ! v["numero"].is_number_integer())
            throw ErroreComando ("ogni voce deve avere 'tipo' e 'numero': " + v.dump());

        auto tipo = v["tipo"].get<std::string>();
        if (std::none_of (tipi.begin(), tipi.end(), [&] (const char* t) { return tipo == t; }))
            throw ErroreComando ("tipo non valido: " + v.dump());

        auto numero = v["numero"].get<int>();
        auto canale = v.value ("canale", 1);
        if (numero < 0 || numero > 127 || canale < 1 || canale > 16)
            throw ErroreComando ("numero (0-127) o canale (1-16) non validi: " + v.dump());
    };

    for (auto& regola : m.value ("regole", json::array()))
    {
        controllaVoce (regola, { "nota", "cc", "programma" });

        if (! regola.contains ("comando") || ! regola["comando"].is_string())
            throw ErroreComando ("ogni regola deve avere 'comando': " + regola.dump());

        auto nome = regola["comando"].get<std::string>();
        auto* comando = registro.trova (nome);

        if (comando == nullptr)
            throw ErroreComando ("comando sconosciuto: " + nome);

        if (! comando->midi)
            throw ErroreComando ("il comando '" + nome + "' non si può usare da MIDI");
    }

    if (m.contains ("avvio"))
    {
        auto& avvio = m["avvio"];
        auto disegnoValido = avvio.is_object() && avvio.contains ("disegno") && avvio["disegno"].is_array() && avvio["disegno"].size() == 8;

        if (disegnoValido)
            for (auto& riga : avvio["disegno"])
                disegnoValido = disegnoValido && riga.is_string() && riga.get<std::string>().size() == 8;

        if (! disegnoValido)
            throw ErroreComando ("'avvio' deve avere 'disegno': 8 righe di 8 caratteri, '.' per i pad spenti");
    }

    for (auto& ritorno : m.value ("ritorno", json::array()))
    {
        controllaVoce (ritorno, { "nota", "cc" });

        if (! ritorno.contains ("quando") || ! ritorno["quando"].is_string())
            throw ErroreComando ("ogni ritorno deve avere 'quando': " + ritorno.dump());

        try
        {
            (void) json::json_pointer (ritorno["quando"].get<std::string>());
        }
        catch (const json::exception&)
        {
            throw ErroreComando ("'quando' deve essere un puntatore in 'stato', come /trasporto/in_riproduzione: " + ritorno.dump());
        }
    }
}

const MappeMidi::Mappa* MappeMidi::mappaDi (const juce::String& dispositivo) const
{
    for (auto& m : mappe)
        if (daUtf8 (m.dati["dispositivo"].get<std::string>()) == dispositivo)
            return &m;

    return nullptr;
}

// Senza mappa è una tastiera, a meno che sia una porta di servizio: quelle secondarie (MIDIIN2...) non portano note.
bool MappeMidi::eTastiera (const juce::String& dispositivo) const
{
    if (auto* m = mappaDi (dispositivo))
        return m->dati.value ("tastiera", false);

    return ! dispositivo.startsWith ("MIDIIN");
}

bool MappeMidi::eTastiera (te::InputDevice& d) const
{
    if (d.getDeviceType() == te::InputDevice::virtualMidiDevice)
        return d.getName() == nomeTastieraSchermo;

    return d.getDeviceType() == te::InputDevice::physicalMidiDevice && eTastiera (d.getName());
}

// La tastiera a schermo è un ingresso virtuale del motore: il motore ne ricorda il nome in Settings.xml e lo ricrea a ogni avvio.
void MappeMidi::creaTastieraSchermo()
{
    auto& dm = sessione.engine.getDeviceManager();

    for (auto& d : dm.getMidiInDevices())
        if (d->getDeviceType() == te::InputDevice::virtualMidiDevice && d->getName() == nomeTastieraSchermo)
        {
            if (! d->isEnabled())
                d->setEnabled (true);
            return;
        }

    (void) dm.createVirtualMidiDevice (nomeTastieraSchermo);
}

//==============================================================================
void MappeMidi::timerCallback()
{
    collegaIngressi();

    // Le porte si cercano una volta al secondo: l'elenco di Windows non è gratis.
    if (++conteggio % 5 == 1)
    {
        riattivaIngressi();
        aggiornaUscite();
    }

    aggiornaRitorno();
}

// Il motore ricrea gli ingressi quando cambia il progetto o si collega un dispositivo: qui si rimette tutto a posto.
void MappeMidi::collegaIngressi()
{
    auto* contesto = sessione.edit().getTransport().getCurrentPlaybackContext();
    auto* traccia = sessione.selezionata();

    if (contesto == nullptr)
        return;

    // Se la traccia selezionata ha scelto una tastiera precisa, la suona solo quella; altrimenti tutte.
    juce::String scelta;
    if (traccia != nullptr)
    {
        auto nome = traccia->state.getProperty (idIngresso).toString();

        for (auto* ingresso : contesto->getAllInputs())
            if (ingresso->getInputDevice().getName() == nome && eTastiera (ingresso->getInputDevice()))
                scelta = nome;
    }

    for (auto* ingresso : contesto->getAllInputs())
    {
        auto& dispositivo = ingresso->getInputDevice();
        auto fisico = dispositivo.getDeviceType() == te::InputDevice::physicalMidiDevice;

        if (! fisico && ! eTastiera (dispositivo))
            continue;

        // Le mappe sono dei dispositivi veri: la tastiera a schermo non ha ascoltatore.
        if (fisico)
        {
            auto& v = ascoltatori[dispositivo.getName()];
            if (v == nullptr)
                v = std::make_unique<Ascoltatore> (*this, dispositivo.getName());

            ingresso->addConsumer (v.get());
        }

        // Una tastiera armata resta sulla sua traccia: spostarla o staccarla toglierebbe l'arm.
        if (ingresso->isRecordingActive())
            continue;

        auto suonaLaSelezionata = traccia != nullptr && eTastiera (dispositivo)
                                   && (scelta.isEmpty() || scelta == dispositivo.getName());

        if (! suonaLaSelezionata)
        {
            if (te::isAttached (*ingresso))
                (void) te::clearFromTargets (*ingresso, nullptr);
        }
        else if (! te::isOnTargetTrack (*ingresso, *traccia, 0))
        {
            // Il monitor sempre acceso fa suonare lo strumento anche a trasporto fermo e senza arm.
            dispositivo.setMonitorMode (te::InputDevice::MonitorMode::on);
            (void) ingresso->setTarget (traccia->itemID, true, nullptr, 0);
        }
    }
}

// Se una porta d'ingresso non si apre (su Windows la tiene un solo programma per volta), il motore la disattiva
// e lo scrive in Settings.xml: da lì non ci riprova più, nemmeno ai riavvii, e la tastiera sparisce dagli ingressi.
// Essenza non disattiva mai un ingresso di proposito: si riprova all'avvio e ogni volta che cambiano le porte collegate.
void MappeMidi::riattivaIngressi()
{
    // L'elenco del motore, non quello di Windows: all'avvio il motore lo riempie qualche istante dopo.
    auto ingressi = sessione.engine.getDeviceManager().getMidiInDevices();

    juce::StringArray porte;
    for (auto& d : ingressi)
        if (d->getDeviceType() == te::InputDevice::physicalMidiDevice)
            porte.add (d->getName());

    if (porte == porteIngresso)
        return;

    porteIngresso = porte;

    for (auto& d : ingressi)
        if (d->getDeviceType() == te::InputDevice::physicalMidiDevice && ! d->isEnabled())
            d->setEnabled (true);   // il motore riapre la porta; se è ancora occupata la ridisattiva
}

void MappeMidi::aggiornaUscite()
{
    auto disponibili = juce::MidiOutput::getAvailableDevices();

    for (auto& m : mappe)
    {
        if (m.dati.value ("ritorno", json::array()).empty() && ! m.dati.contains ("avvio"))
            continue;

        auto nome = daUtf8 (m.dati["dispositivo"].get<std::string>());
        auto& uscita = uscite[nome];

        auto presente = std::find_if (disponibili.begin(), disponibili.end(),
                                      [&] (const juce::MidiDeviceInfo& d) { return d.name == nome; });

        if (presente == disponibili.end())
        {
            uscita = {};   // scollegato: al ritorno si riapre e si rimandano tutti i LED
            continue;
        }

        if (uscita.porta == nullptr)
        {
            // La porta la tiene Essenza: il motore non deve aprirla (su Windows un solo programma per volta).
            auto& dm = sessione.engine.getDeviceManager();
            for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
                if (auto d = dm.getMidiOutDevice (i); d != nullptr && d->getName() == nome && d->isEnabled())
                    d->setEnabled (false);

            uscita.porta = juce::MidiOutput::openDevice (presente->identifier);
            uscita.acceso.clear();
        }
    }
}

void MappeMidi::aggiornaRitorno()
{
    if (uscite.empty())
        return;

    // Direttamente dalla funzione del comando: 'esegui' avviserebbe l'interfaccia cinque volte al secondo.
    auto* comandoStato = registro.trova ("stato");
    if (comandoStato == nullptr)
        return;

    auto stato = comandoStato->esegui (json::object());

    for (auto& m : mappe)
    {
        auto u = uscite.find (daUtf8 (m.dati["dispositivo"].get<std::string>()));
        if (u == uscite.end() || u->second.porta == nullptr)
            continue;

        if (salutoInCorso (m, u->second, stato))
            continue;

        auto ritorni = m.dati.value ("ritorno", json::array());

        for (size_t i = 0; i < ritorni.size(); ++i)
        {
            auto& r = ritorni[i];
            json::json_pointer quando (r["quando"].get<std::string>());
            auto acceso = stato.contains (quando) && stato[quando].is_boolean() && stato[quando].get<bool>();

            auto precedente = u->second.acceso.find (i);
            if (precedente != u->second.acceso.end() && precedente->second == acceso)
                continue;

            u->second.acceso[i] = acceso;

            auto valore = (juce::uint8) juce::jlimit (0, 127, acceso ? r.value ("acceso", 127) : r.value ("spento", 0));

            if (r["tipo"].get<std::string>() == "nota")
                u->second.porta->sendMessageNow (juce::MidiMessage::noteOn (canaleDi (r), r["numero"].get<int>(), valore));
            else
                u->second.porta->sendMessageNow (juce::MidiMessage::controllerEvent (canaleDi (r), r["numero"].get<int>(), valore));
        }
    }
}

void MappeMidi::mandaDisegno (const json& avvio, Uscita& uscita, int colore)
{
    auto canale = canaleDi (avvio);
    auto disegno = avvio["disegno"];

    // Prima riga del disegno = riga in alto della griglia; la riga in basso parte dalla nota 0.
    for (int riga = 0; riga < 8; ++riga)
        for (int colonna = 0; colonna < 8; ++colonna)
            if (disegno[(size_t) riga].get<std::string>()[(size_t) colonna] != '.')
                uscita.porta->sendMessageNow (juce::MidiMessage::noteOn (canale, (7 - riga) * 8 + colonna, (juce::uint8) colore));
}

bool MappeMidi::salutoInCorso (const Mappa& m, Uscita& uscita, const json& stato)
{
    if (! m.dati.contains ("avvio"))
        return false;

    auto& avvio = m.dati["avvio"];
    auto nome = daUtf8 (m.dati["dispositivo"].get<std::string>());
    auto adesso = juce::Time::getMillisecondCounter();
    auto voce = fineSaluto.find (nome);

    if (voce == fineSaluto.end())
    {
        // Vale anche da prova: la porta MIDI è aperta, e il colore dice se lo è anche la scheda audio.
        auto audioAperto = stato.contains ("audio") && stato["audio"].value ("aperto", false);
        mandaDisegno (avvio, uscita, audioAperto ? avvio.value ("colore", 13) : avvio.value ("colore_problema", 5));
        fineSaluto[nome] = adesso + (juce::uint32) (avvio.value ("secondi", 15.0) * 1000.0);
        return true;
    }

    if (voce->second == 0)
        return false;

    if ((juce::int32) (adesso - voce->second) < 0)
        return true;

    mandaDisegno (avvio, uscita, 0);
    voce->second = 0;
    uscita.acceso.clear();   // così i LED di stato si rimandano tutti
    return false;
}

void MappeMidi::spegniTutto()
{
    for (auto& m : mappe)
    {
        auto u = uscite.find (daUtf8 (m.dati["dispositivo"].get<std::string>()));
        if (u == uscite.end() || u->second.porta == nullptr)
            continue;

        auto nome = daUtf8 (m.dati["dispositivo"].get<std::string>());
        auto saluto = fineSaluto.find (nome);

        if (m.dati.contains ("avvio") && saluto != fineSaluto.end() && saluto->second != 0)
        {
            mandaDisegno (m.dati["avvio"], u->second, 0);
            saluto->second = 0;
        }

        for (auto& r : m.dati.value ("ritorno", json::array()))
        {
            auto valore = (juce::uint8) juce::jlimit (0, 127, r.value ("spento", 0));

            if (r["tipo"].get<std::string>() == "nota")
                u->second.porta->sendMessageNow (juce::MidiMessage::noteOn (canaleDi (r), r["numero"].get<int>(), valore));
            else
                u->second.porta->sendMessageNow (juce::MidiMessage::controllerEvent (canaleDi (r), r["numero"].get<int>(), valore));
        }
    }

    uscite.clear();
}

//==============================================================================
void MappeMidi::ricevi (const juce::String& dispositivo, const juce::MidiMessage& m)
{
    ultimiMessaggi[dispositivo] = m.getDescription();

    if (daImparare.has_value())
    {
        apprendi (dispositivo, m);
        return;
    }

    if (auto* mappa = mappaDi (dispositivo))
        applica (*mappa, m);
}

void MappeMidi::applica (const Mappa& mappa, const juce::MidiMessage& m)
{
    auto controllo = leggiControllo (m);

    for (auto& regola : mappa.dati.value ("regole", json::array()))
    {
        if (regola["tipo"].get<std::string>() != controllo.tipo
             || regola["numero"].get<int>() != controllo.numero
             || (regola.contains ("canale") && regola["canale"].get<int>() != m.getChannel()))
            continue;

        auto argomenti = regola.value ("argomenti", json::object());

        // Un pulsante manda anche il rilascio (CC a 0): il comando parte solo alla pressione.
        if (! contieneValore (argomenti) && controllo.valore < 0.5 && controllo.tipo == "cc")
            continue;

        try
        {
            registro.esegui (regola["comando"].get<std::string>(), sostituisciValore (argomenti, controllo.valore));
        }
        catch (const std::exception& e)
        {
            ultimoErrore = regola["comando"].get<std::string>() + ": " + e.what();
        }
    }
}

void MappeMidi::impara (const std::string& comando, const json& argomenti)
{
    auto* c = registro.trova (comando);

    if (c == nullptr)
        throw ErroreComando ("comando sconosciuto: " + comando);

    if (! c->midi)
        throw ErroreComando ("il comando '" + comando + "' non si può usare da MIDI");

    daImparare = json { { "comando", comando }, { "argomenti", argomenti } };
    ultimoAppreso = nullptr;
}

void MappeMidi::annullaImpara()
{
    daImparare.reset();
}

void MappeMidi::apprendi (const juce::String& dispositivo, const juce::MidiMessage& m)
{
    auto controllo = leggiControllo (m);

    // Le nuove mappe restano tastiere: chi impara un tasto non deve perdere le note del resto della tastiera.
    json mappa = { { "dispositivo", utf8 (dispositivo) }, { "tastiera", eTastiera (dispositivo) },
                   { "regole", json::array() }, { "ritorno", json::array() } };

    if (auto* esistente = mappaDi (dispositivo))
        mappa = esistente->dati;

    json regola = *daImparare;
    regola["tipo"] = controllo.tipo;
    regola["numero"] = controllo.numero;
    regola["canale"] = m.getChannel();

    // Lo stesso controllo non può fare due cose: la nuova regola prende il posto della vecchia.
    json regole = json::array();
    for (auto& r : mappa.value ("regole", json::array()))
        if (r["tipo"] != regola["tipo"] || r["numero"] != regola["numero"] || r.value ("canale", regola["canale"].get<int>()) != regola["canale"])
            regole.push_back (r);

    regole.push_back (regola);
    mappa["regole"] = regole;

    daImparare.reset();

    try
    {
        imposta (mappa);
        ultimoAppreso = { { "dispositivo", utf8 (dispositivo) }, { "regola", regola } };
    }
    catch (const std::exception& e)
    {
        ultimoErrore = std::string ("mappa_impara: ") + e.what();
    }
}

json MappeMidi::imposta (const json& mappa)
{
    controlla (mappa);
    scrivi (mappa);
    carica();
    return elenco();
}

void MappeMidi::scrivi (const json& mappa)
{
    auto nome = daUtf8 (mappa["dispositivo"].get<std::string>());
    auto file = cartella.getChildFile (juce::File::createLegalFileName (nome).toLowerCase().replaceCharacter (' ', '-') + ".json");

    if (auto* esistente = mappaDi (nome))
        file = esistente->file;

    if (! cartella.createDirectory() || ! file.replaceWithText (daUtf8 (mappa.dump (2))))
        throw ErroreComando ("impossibile scrivere " + utf8 (file.getFullPathName()));
}

//==============================================================================
json MappeMidi::elenco() const
{
    json lista = json::array();
    for (auto& m : mappe)
    {
        auto voce = m.dati;
        voce["file"] = utf8 (m.file.getFullPathName());
        lista.push_back (voce);
    }

    json err = json::array();
    for (auto& e : errori)
        err.push_back (utf8 (e));

    json j = { { "cartella", utf8 (cartella.getFullPathName()) }, { "mappe", lista }, { "errori", err },
               { "in_ascolto", daImparare.has_value() } };

    if (! ultimoAppreso.is_null())    j["ultimo_appreso"] = ultimoAppreso;
    if (! ultimoErrore.empty())       j["ultimo_errore"] = ultimoErrore;

    return j;
}

json MappeMidi::dispositivi() const
{
    json ingressi = json::array();
    auto* traccia = sessione.selezionata();
    auto* contesto = sessione.edit().getTransport().getCurrentPlaybackContext();

    for (auto& d : sessione.engine.getDeviceManager().getMidiInDevices())
    {
        if (d->getDeviceType() != te::InputDevice::physicalMidiDevice)
            continue;

        json j = { { "nome", utf8 (d->getName()) }, { "attivo", d->isEnabled() }, { "tastiera", eTastiera (d->getName()) },
                   { "mappa", mappaDi (d->getName()) != nullptr } };

        if (contesto != nullptr && traccia != nullptr)
            for (auto* ingresso : contesto->getAllInputs())
                if (&ingresso->getInputDevice() == d.get())
                    j["suona_la_traccia_selezionata"] = te::isOnTargetTrack (*ingresso, *traccia, 0);

        auto ultimo = ultimiMessaggi.find (d->getName());
        if (ultimo != ultimiMessaggi.end())
            j["ultimo_messaggio"] = utf8 (ultimo->second);

        ingressi.push_back (j);
    }

    json usciteJson = json::array();
    for (auto& d : juce::MidiOutput::getAvailableDevices())
    {
        auto u = uscite.find (d.name);
        auto clock = false;

        auto& dm = sessione.engine.getDeviceManager();
        for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
            if (auto* motore = dm.getMidiOutDevice (i); motore != nullptr && motore->getName() == d.name)
                clock = motore->isEnabled() && motore->isSendingClock();

        usciteJson.push_back ({ { "nome", utf8 (d.name) }, { "ritorno_attivo", u != uscite.end() && u->second.porta != nullptr }, { "clock", clock } });
    }

    return { { "ingressi", ingressi }, { "uscite", usciteJson } };
}
