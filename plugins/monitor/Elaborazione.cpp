#include "Elaborazione.h"
#include "Vista.h"

using namespace monitor;
using namespace essenza;

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;

        auto interruttore = [&p] (const char* id, const char* nome, bool predefinito)
        {
            p.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, String::fromUTF8 (nome), predefinito));
        };

        interruttore (id::note,       "Note",           true);
        interruttore (id::cc,         "CC",             true);
        interruttore (id::pitchBend,  "Pitch bend",     true);
        interruttore (id::aftertouch, "Aftertouch",     true);
        interruttore (id::programma,  "Program change", true);
        interruttore (id::sysex,      "SysEx",          true);
        interruttore (id::sistema,    "Start e stop",   true);
        interruttore (id::clock,      "Clock",          false);
        interruttore (id::sensing,    "Active sensing", false);

        auto tutti = [] (int v, int) { return v <= 0 ? String ("tutti") : String (v); };
        auto daTutti = [] (const String& t) { return t.trim().toLowerCase().startsWith ("t") ? 0 : t.getIntValue(); };
        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::canale, 1 }, "Canale", 0, 16, 0,
                                                    AudioParameterIntAttributes().withStringFromValueFunction (tutti)
                                                                                 .withValueFromStringFunction (daTutti)));

        // Le note si scrivono anche col nome (C4 = 60).
        auto nota = [] (int v, int) { return monitor::nomeNota (v); };
        auto daNota = [] (const String& t)
        {
            auto s = t.trim();
            if (s.containsOnly ("0123456789"))
                return s.getIntValue();
            for (int n = 0; n < 128; ++n)
                if (monitor::nomeNota (n).equalsIgnoreCase (s))
                    return n;
            return s.getIntValue();
        };
        auto attributiNota = AudioParameterIntAttributes().withStringFromValueFunction (nota).withValueFromStringFunction (daNota);
        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::notaMin, 1 }, "Nota da", 0, 127, 0, attributiNota));
        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::notaMax, 1 }, "Nota a", 0, 127, 127, attributiNota));

        auto numeroCc = [] (int v, int) { return v < 0 ? String ("tutti") : String (v); };
        auto daNumeroCc = [] (const String& t) { return t.trim().toLowerCase().startsWith ("t") ? -1 : t.getIntValue(); };
        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::numeroCc, 1 }, "Numero CC", -1, 127, -1,
                                                    AudioParameterIntAttributes().withStringFromValueFunction (numeroCc)
                                                                                 .withValueFromStringFunction (daNumeroCc)));

        interruttore (id::pausa, "Pausa", false);

        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::log, 1 }, "Log", 1, 99999, 1,
                                                    AudioParameterIntAttributes().withAutomatable (false)));
        return p;
    }

    // Le istanze vive nello stesso processo: due monitor non scrivono mai lo stesso file.
    juce::CriticalSection& bloccoIstanze()        { static juce::CriticalSection c; return c; }
    juce::Array<Elaborazione*>& istanze()         { static juce::Array<Elaborazione*> a; return a; }

    void scriviNumero (juce::AudioProcessorValueTreeState& parametri, int n)
    {
        if (auto* p = parametri.getParameter (id::log))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) n));
    }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withInput  ("Ingresso", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "MonitorMidi", creaParametri())
{
    {
        const juce::ScopedLock sl (bloccoIstanze());
        istanze().add (this);
    }

    scriviNumero (parametri, 0);   // nessun numero valido: numeroLibero ne sceglie uno
    numeroLibero();
    startTimerHz (30);
}

Elaborazione::~Elaborazione()
{
    stopTimer();
    const juce::ScopedLock sl (bloccoIstanze());
    istanze().removeFirstMatchingValue (this);
}

void Elaborazione::numeroLibero()
{
    const juce::ScopedLock sl (bloccoIstanze());

    auto usato = [this] (int n)
    {
        for (auto* altra : istanze())
            if (altra != this && (int) altra->valore (id::log) == n)
                return true;
        return false;
    };

    auto n = (int) valore (id::log);
    if (n > 1 && ! usato (n))
        return;

    auto& caso = juce::Random::getSystemRandom();
    do
        n = 2 + caso.nextInt (99998);
    while (usato (n));

    scriviNumero (parametri, n);
}

bool Elaborazione::isBusesLayoutSupported (const BusesLayout& layout) const
{
    auto canali = layout.getMainOutputChannelSet();
    if (canali != juce::AudioChannelSet::mono() && canali != juce::AudioChannelSet::stereo())
        return false;
    return layout.getMainInputChannelSet() == canali;
}

//==============================================================================
void Elaborazione::processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer& midi)
{
    // L'audio resta com'è e il MIDI esce così come è entrato: qui si copia soltanto.
    if (midi.isEmpty() || inPausa())
        return;

    Evento base;
    base.ora = (double) juce::Time::currentTimeMillis();
    double battitiAlSecondo = 0.0;

    if (auto* testina = getPlayHead())
    {
        if (auto pos = testina->getPosition())
        {
            base.inMoto = pos->getIsPlaying();

            if (auto s = pos->getTimeInSeconds())
            {
                base.haTempo = true;
                base.secondi = *s;
            }

            if (auto q = pos->getPpqPosition())
            {
                base.haPpq = true;
                base.ppq = *q;
            }

            if (auto bpm = pos->getBpm())
                battitiAlSecondo = *bpm / 60.0;

            if (auto misura = pos->getTimeSignature())
                if (auto inizio = pos->getPpqPositionOfLastBarStart())
                {
                    base.haMisura = true;
                    base.numeratore = misura->numerator;
                    base.denominatore = misura->denominator;
                    base.ppqBattuta = *inizio;
                }
        }
    }

    for (const auto m : midi)
    {
        auto scarto = m.samplePosition / fc;
        auto e = base;
        e.ora += scarto * 1000.0;

        if (e.inMoto)
        {
            e.secondi += scarto;
            e.ppq += scarto * battitiAlSecondo;
        }

        e.lunghezza = m.numBytes;
        std::memcpy (e.dati, m.data, (size_t) juce::jmin (m.numBytes, Evento::maxByte));

        const auto scrittura = coda.write (1);
        if (scrittura.blockSize1 > 0)
            posti[(size_t) scrittura.startIndex1] = e;
        else
            traboccati.fetch_add (1);
    }
}

//==============================================================================
bool Elaborazione::passa (const Evento& e) const
{
    auto acceso = [this] (const char* id) { return valore (id) > 0.5f; };
    auto t = tipoDi (e);

    if (auto c = canaleDi (e); c > 0)
    {
        auto voluto = (int) valore (id::canale);
        if (voluto > 0 && c != voluto)
            return false;
    }

    auto nellIntervallo = [&]
    {
        auto nota = e.lunghezza > 1 ? (int) e.dati[1] : 0;
        return nota >= (int) valore (id::notaMin) && nota <= (int) valore (id::notaMax);
    };

    switch (t)
    {
        case Tipo::notaOn:
        case Tipo::notaOff:       return acceso (id::note) && nellIntervallo();
        case Tipo::pressionePoli: return acceso (id::aftertouch) && nellIntervallo();
        case Tipo::cc:
        {
            auto voluto = (int) valore (id::numeroCc);
            return acceso (id::cc) && (voluto < 0 || (e.lunghezza > 1 && e.dati[1] == voluto));
        }
        case Tipo::pitchBend:     return acceso (id::pitchBend);
        case Tipo::aftertouch:    return acceso (id::aftertouch);
        case Tipo::programma:     return acceso (id::programma);
        case Tipo::sysex:         return acceso (id::sysex);
        case Tipo::clock:         return acceso (id::clock);
        case Tipo::sensing:       return acceso (id::sensing);
        case Tipo::start:
        case Tipo::stop:
        case Tipo::continua:
        case Tipo::sistema:
        case Tipo::numero:        break;
    }
    return acceso (id::sistema);
}

void Elaborazione::timerCallback()
{
    juce::String righe;

    auto leggi = [&] (int inizio, int quanti)
    {
        for (int i = inizio; i < inizio + quanti; ++i)
        {
            const auto& e = posti[(size_t) i];
            if (! passa (e))
                continue;

            ++numerati;
            ++contatori[(size_t) tipoDi (e)];
            eventi.push_back (e);
            if ((int) eventi.size() > capacitaStoria)
                eventi.pop_front();

            righe << rigaJson (e, numerati) << "\n";
        }
    };

    {
        const auto lettura = coda.read (coda.getNumReady());
        leggi (lettura.startIndex1, lettura.blockSize1);
        leggi (lettura.startIndex2, lettura.blockSize2);
    }

    if (righe.isNotEmpty())
        scrivi (righe);
    else if (uscita != nullptr && (int) valore (id::log) != numeroAperto)
        uscita.reset();   // l'host ha cambiato il numero: il prossimo messaggio va nel file nuovo
}

//==============================================================================
juce::File Elaborazione::cartella()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Essenza").getChildFile ("Log MIDI");
}

juce::File Elaborazione::fileCorrente() const
{
    return cartella().getChildFile ("corrente-" + juce::String ((int) valore (id::log)) + ".jsonl");
}

void Elaborazione::scrivi (const juce::String& righe)
{
    auto n = (int) valore (id::log);

    if (uscita == nullptr || n != numeroAperto)
    {
        uscita.reset();
        cartella().createDirectory();
        auto file = fileCorrente();
        file.deleteFile();   // ogni monitor riparte da un file vuoto
        uscita = std::make_unique<juce::FileOutputStream> (file);
        numeroAperto = n;

        if (uscita->failedToOpen())
        {
            uscita.reset();
            return;
        }
    }

    uscita->writeText (righe, false, false, nullptr);
    uscita->flush();

    if (uscita->getPosition() > dimensioneMassima)
    {
        // Rotazione: il file pieno diventa .1 (quello di prima si perde) e si riparte.
        uscita.reset();
        auto file = fileCorrente();
        auto vecchio = file.withFileExtension ("1.jsonl");
        vecchio.deleteFile();
        file.moveFileTo (vecchio);
    }
}

void Elaborazione::cancella()
{
    eventi.clear();
    contatori.fill (0);
    numerati = 0;
    traboccati = 0;

    uscita.reset();
    auto file = fileCorrente();
    file.deleteFile();
    file.withFileExtension ("1.jsonl").deleteFile();
}

juce::File Elaborazione::salva (const juce::String& formato)
{
    auto adesso = juce::Time::getCurrentTime();
    auto file = cartella().getChildFile ("Monitor MIDI " + adesso.formatted ("%Y-%m-%d %H-%M-%S") + "." + formato);
    cartella().createDirectory();

    auto primo = numerati - (juce::int64) eventi.size() + 1;
    juce::String testo;

    if (formato == "csv")
    {
        testo << intestazioneCsv() << "\r\n";
        auto n = primo;
        for (auto& e : eventi)
            testo << rigaCsv (e, n++) << "\r\n";
    }
    else if (formato == "json")
    {
        testo << "{\n  \"salvato\": \"" << adesso.toISO8601 (true) << "\",\n  \"contatori\": {";
        bool primoTipo = true;
        for (int t = 0; t < numeroTipi; ++t)
            if (contatori[(size_t) t] > 0)
            {
                testo << (primoTipo ? "" : ",") << " \"" << chiave ((Tipo) t) << "\": " << contatori[(size_t) t];
                primoTipo = false;
            }
        testo << " },\n  \"messaggi\": [\n";
        auto n = primo;
        for (auto& e : eventi)
        {
            testo << "    " << rigaJson (e, n) << (n < numerati ? ",\n" : "\n");
            ++n;
        }
        testo << "  ]\n}\n";
    }
    else
    {
        testo << "Essenza Monitor MIDI, " << adesso.formatted ("%d/%m/%Y %H:%M:%S") << "\r\n";
        for (int t = 0; t < numeroTipi; ++t)
            if (contatori[(size_t) t] > 0)
                testo << "  " << sigla ((Tipo) t).paddedRight (' ', 10) << contatori[(size_t) t] << "\r\n";
        testo << "\r\n" << "ORA           TEMPO S    BATTUTA    CH  TIPO       DATI        VALORE\r\n";
        for (auto& e : eventi)
            testo << rigaTesto (e) << "\r\n";
    }

    if (! file.replaceWithText (testo, false, false, nullptr))
        return {};
    return file;
}

//==============================================================================
void Elaborazione::getStateInformation (juce::MemoryBlock& dati)
{
    if (auto xml = parametri.copyState().createXml())
        copyXmlToBinary (*xml, dati);
}

void Elaborazione::setStateInformation (const void* dati, int dimensione)
{
    if (auto xml = getXmlFromBinary (dati, dimensione))
        if (xml->hasTagName (parametri.state.getType()))
            parametri.replaceState (juce::ValueTree::fromXml (*xml));

    numeroLibero();
}

juce::AudioProcessorEditor* Elaborazione::createEditor()
{
    return new Vista (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
