#include "Elaborazione.h"
#include "Vista.h"

using namespace campionatore;
using namespace essenza;

//==============================================================================
// Le voci
void campionatore::Voce::parti (int n, float velocita, const Impostazioni& im, juce::uint32 o)
{
    nota = n;
    ordine = o;
    tenuta = false;
    intero = im.intero;
    pos = im.inizio;
    guadagno = (1.0f - im.sensibilita) + im.sensibilita * velocita;
    inv.parti();
}

void campionatore::Voce::elabora (const Campione& c, const Impostazioni& im, float* l, float* r, int n)
{
    auto lunghezza = c.lunghezza();
    auto inizio = im.inizio, fine = im.fine;
    if (fine - inizio < 2.0)
    {
        ferma();
        return;
    }

    auto passo = im.rapporto * std::pow (2.0, (nota - im.nota + im.accordatura + im.bend) / 12.0);
    auto* a = c.dati.getReadPointer (0);
    auto* b = c.dati.getReadPointer (c.dati.getNumChannels() > 1 ? 1 : 0);
    auto ultimo = lunghezza - 1;

    // Interpolazione di Hermite a quattro punti.
    auto leggi = [ultimo] (const float* x, int i, float t)
    {
        auto p0 = x[juce::jlimit (0, ultimo, i - 1)], p1 = x[juce::jlimit (0, ultimo, i)];
        auto p2 = x[juce::jlimit (0, ultimo, i + 1)], p3 = x[juce::jlimit (0, ultimo, i + 2)];
        auto c1 = 0.5f * (p2 - p0);
        auto c2 = p0 - 2.5f * p1 + 2.0f * p2 - 0.5f * p3;
        auto c3 = 0.5f * (p3 - p0) + 1.5f * (p1 - p2);
        return ((c3 * t + c2) * t + c1) * t + p1;
    };

    for (int k = 0; k < n; ++k)
    {
        if (pos >= fine)
        {
            if (! im.loop)
            {
                ferma();
                return;
            }
            pos = inizio + std::fmod (pos - inizio, fine - inizio);
        }

        auto e = inv.avanza (im.inviluppo);
        if (! inv.attivo())
            return;

        auto g = e * guadagno;
        if (! im.loop)   // 3 ms di dissolvenza prima della fine: un taglio a metà del suono non scatta
            g *= (float) juce::jmin (1.0, (fine - pos) / (passo * im.sfumatura));

        auto i = (int) pos;
        auto t = (float) (pos - i);
        l[k] += leggi (a, i, t) * g;
        r[k] += leggi (b, i, t) * g;
        pos += passo;
    }
}

//==============================================================================
namespace
{
    struct Valore { juce::String id; float v; };
    struct PresetFabbrica { const char* nome; std::vector<Valore> valori; };   // ciò che non c'è resta al predefinito

    const PresetFabbrica fabbrica[] =
    {
        { "Base",     {} },
        { "Colpo",    { { id::intero, 1 }, { id::attacco, 0.001f }, { id::rilascio, 0.05f }, { id::velocita, 0.9f } } },
        { "Frase",    { { id::intero, 1 }, { id::velocita, 0.0f } } },
        { "Tastiera", { { id::attacco, 0.003f }, { id::decadimento, 1.5f }, { id::sostegno, 0.6f }, { id::rilascio, 0.4f } } },
        { "Pad",      { { id::loop, 1 }, { id::attacco, 0.8f }, { id::rilascio, 2.5f }, { id::velocita, 0.3f } } },
    };

    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri (Elaborazione& e)
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;

        auto logaritmica = [] (float da, float a)
        {
            return NormalisableRange<float> (da, a,
                                             [] (float x0, float x1, float x) { return x0 * std::pow (x1 / x0, x); },
                                             [] (float x0, float x1, float y) { return std::log (y / x0) / std::log (x1 / x0); });
        };
        auto testoTempo = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return tempo (v); })
                                                         .withValueFromStringFunction (leggiCome (Unita::secondi));
        auto testoPc = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return numero (v * 100.0f, 1) + " %"; })
                                                      .withValueFromStringFunction (leggiCome (Unita::percento));

        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::nota, 1 }, "Nota", 0, 127, 60,
                                                    AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return nomeNota (v); })
                                                                                 .withValueFromStringFunction (daNomeNota)));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::accordatura, 1 }, "Accordatura", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.004f ? "+" : "") + numero (v, 2) + " st"; })
                                                                                     .withValueFromStringFunction (leggiCome (Unita::nessuna))));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::inizio, 1 }, "Inizio", NormalisableRange<float> (0.0f, 1.0f), 0.0f, testoPc));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::fine, 1 }, "Fine", NormalisableRange<float> (0.0f, 1.0f), 1.0f, testoPc));
        p.add (std::make_unique<AudioParameterBool> (ParameterID { id::loop, 1 }, "Loop", false));
        p.add (std::make_unique<AudioParameterBool> (ParameterID { id::intero, 1 }, "Intero", false));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::attacco, 1 }, "Attacco", logaritmica (0.001f, 5.0f), 0.002f, testoTempo));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::decadimento, 1 }, "Decadimento", logaritmica (0.005f, 10.0f), 0.3f, testoTempo));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::sostegno, 1 }, "Sostegno", NormalisableRange<float> (0.0f, 1.0f), 1.0f, testoPc));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::rilascio, 1 }, "Rilascio", logaritmica (0.005f, 10.0f), 0.15f, testoTempo));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::velocita, 1 }, "Velocità"_u, NormalisableRange<float> (0.0f, 1.0f), 0.7f, testoPc));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::volume, 1 }, "Volume", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return decibel (v, 1, true); })
                                                                                     .withValueFromStringFunction (leggiCome (Unita::nessuna))));
        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::casella, 1 }, "Casella", 1, 99999, 1,
                                                    AudioParameterIntAttributes().withAutomatable (false)));
        p.add (std::make_unique<AudioParameterInt> (ParameterID { id::campione, 1 }, "Campione", 0, 99999, 0,
                                                    AudioParameterIntAttributes().withAutomatable (false)
                                                                                 .withStringFromValueFunction ([&e] (int, int) { return e.nomeCampione; })
                                                                                 .withValueFromStringFunction ([] (const String& t) { return t.getIntValue(); })));
        return p;
    }

    // Le istanze vive nello stesso processo: due campionatori non leggono mai la stessa casella.
    juce::CriticalSection& bloccoIstanze()        { static juce::CriticalSection c; return c; }
    juce::Array<Elaborazione*>& istanze()         { static juce::Array<Elaborazione*> a; return a; }

    void scriviIntero (juce::AudioProcessorValueTreeState& parametri, const char* id, int n)
    {
        if (auto* p = parametri.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) n));
    }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withOutput ("Uscita", juce::AudioChannelSet::stereo(), true)),
      nomeCampione ("nessun campione"),
      parametri (*this, nullptr, "Campionatore", creaParametri (*this))
{
    preset.impostaNome (fabbrica[0].nome);
    {
        const juce::ScopedLock sl (bloccoIstanze());
        istanze().add (this);
    }
    scriviIntero (parametri, id::casella, 0);   // nessun numero valido: casellaLibera ne sceglie uno
    casellaLibera();
    parametri.addParameterListener (id::campione, this);
    startTimerHz (10);
}

Elaborazione::~Elaborazione()
{
    stopTimer();
    parametri.removeParameterListener (id::campione, this);
    const juce::ScopedLock sl (bloccoIstanze());
    istanze().removeFirstMatchingValue (this);
}

void Elaborazione::casellaLibera()
{
    const juce::ScopedLock sl (bloccoIstanze());

    auto usata = [this] (int n)
    {
        for (auto* altra : istanze())
            if (altra != this && (int) altra->valore (id::casella) == n)
                return true;
        return false;
    };

    auto n = (int) valore (id::casella);
    if (n > 1 && ! usata (n))
        return;

    auto& caso = juce::Random::getSystemRandom();
    do
        n = 2 + caso.nextInt (99998);
    while (usata (n));

    scriviIntero (parametri, id::casella, n);
}

void Elaborazione::timerCallback()
{
    leggiRichiesta();
}

void Elaborazione::parameterChanged (const juce::String&, float)
{
    // «Campione» cambiato dall'host: c'è una richiesta. Dal thread audio (la stessa modifica arriva anche lì) non si carica.
    if (! annotando && juce::MessageManager::existsAndIsCurrentThread())
        leggiRichiesta();
}

void Elaborazione::leggiRichiesta()
{
    auto richiesta = cartellaRichieste().getChildFile ("richiesta-" + juce::String ((int) valore (id::casella)) + ".json");
    if (! richiesta.existsAsFile())
        return;

    auto dati = juce::JSON::parse (richiesta);
    richiesta.deleteFile();

    if (dati.getProperty ("togli", false))
    {
        togli();
        return;
    }
    auto percorso = dati.getProperty ("file", "").toString();
    if (! juce::File::isAbsolutePath (percorso))
    {
        errore = "percorso non assoluto: " + percorso;
        annota();
        return;
    }
    carica (juce::File (percorso), (double) dati.getProperty ("inizio", 0.0), (double) dati.getProperty ("durata", 0.0));
}

//==============================================================================
bool Elaborazione::carica (const juce::File& file, double inizio, double durata)
{
    juce::String motivo;
    std::shared_ptr<const Campione> nuovo (leggiCampione (file, inizio, durata, motivo).release());
    if (nuovo == nullptr)
    {
        errore = motivo;
        annota();
        return false;
    }

    auto vecchio = attuale;   // si libera qui, fuori dal blocco
    {
        const juce::SpinLock::ScopedLockType l (blocco);
        attuale = nuovo;
    }
    errore.clear();
    annota();
    return true;
}

void Elaborazione::togli()
{
    auto vecchio = attuale;
    {
        const juce::SpinLock::ScopedLockType l (blocco);
        attuale.reset();
    }
    errore.clear();
    annota();
}

juce::String Elaborazione::descrizione() const
{
    juce::String testo;
    if (attuale != nullptr)
        testo = attuale->nome() + " (" + tempo (attuale->secondi()) + ")";
    else if (auto f = parametri.state.getProperty ("file").toString(); f.isNotEmpty())
        testo = "manca: " + juce::File (f).getFileName();
    else
        testo = "nessun campione";

    if (errore.isNotEmpty())
        testo << " - non caricato: " << errore;
    return testo;
}

void Elaborazione::annota()
{
    auto& stato = parametri.state;
    if (attuale != nullptr)
    {
        stato.setProperty ("file", attuale->file.getFullPathName(), nullptr);
        stato.setProperty ("inizioFile", attuale->inizioFile, nullptr);
        stato.setProperty ("durataFile", attuale->durataFile, nullptr);
    }
    else if (errore.isEmpty())
    {
        stato.removeProperty ("file", nullptr);
        stato.removeProperty ("inizioFile", nullptr);
        stato.removeProperty ("durataFile", nullptr);
    }

    nomeCampione = descrizione();
    caricamenti = (caricamenti + 1) % 99999;
    const juce::ScopedValueSetter<bool> intanto (annotando, true);
    scriviIntero (parametri, id::campione, caricamenti);   // cambia il valore: l'host sa che lo stato è cambiato
}

//==============================================================================
bool Elaborazione::isBusesLayoutSupported (const BusesLayout& layout) const
{
    auto uscita = layout.getMainOutputChannelSet();
    return uscita == juce::AudioChannelSet::mono() || uscita == juce::AudioChannelSet::stereo();
}

void Elaborazione::prepareToPlay (double frequenza, int dimensione)
{
    fc = frequenza;
    miscela.setSize (2, juce::jmax (1, dimensione));
    for (auto& v : voci)
        v.ferma();
    guadagno.reset (fc, 0.02);
    guadagno.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::volume)));
}

void Elaborazione::notaOn (int nota, float velocita)
{
    // Una voce libera; altrimenti quella in rilascio più bassa; altrimenti la più vecchia.
    Voce* scelta = nullptr;
    for (auto& v : voci)
        if (! v.attiva()) { scelta = &v; break; }

    if (scelta == nullptr)
        for (auto& v : voci)
            if (v.rilasciata() && (scelta == nullptr || v.livello() < scelta->livello()))
                scelta = &v;

    if (scelta == nullptr)
        for (auto& v : voci)
            if (scelta == nullptr || v.ordine < scelta->ordine)
                scelta = &v;

    scelta->parti (nota, velocita, im, ++contatore);
}

void Elaborazione::notaOff (int nota)
{
    for (auto& v : voci)
        if (v.attiva() && v.nota == nota && ! v.rilasciata() && ! v.tenuta)
        {
            if (pedale)
                v.tenuta = true;
            else
                v.lascia();
        }
}

void Elaborazione::tutteSpente()
{
    for (auto& v : voci)
        v.sfuma();
    pedale = false;
}

void Elaborazione::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals senzaDenormali;

    auto n = buffer.getNumSamples();
    buffer.clear();

    const juce::SpinLock::ScopedTryLockType l (blocco);
    if (n == 0 || ! l.isLocked())   // il message thread sta cambiando campione: un blocco di silenzio
    {
        midi.clear();
        return;
    }

    auto* c = attuale.get();
    if (c != suonato)
    {
        for (auto& v : voci)
            v.ferma();
        suonato = c;
    }

    if (miscela.getNumSamples() < n)
        miscela.setSize (2, n, false, false, true);
    miscela.clear();

    // Le impostazioni del blocco.
    im.nota = (int) valore (id::nota);
    im.accordatura = valore (id::accordatura);
    im.loop = valore (id::loop) > 0.5f;
    im.intero = valore (id::intero) > 0.5f;
    im.sensibilita = valore (id::velocita);
    im.inviluppo = Inviluppo::calcola (valore (id::attacco), valore (id::decadimento), valore (id::sostegno), valore (id::rilascio), fc);
    im.sfumatura = 0.003 * fc;
    if (c != nullptr)
    {
        auto lunghezza = (double) c->lunghezza();
        auto a = valore (id::inizio) * lunghezza, b = valore (id::fine) * lunghezza;
        im.inizio = juce::jmin (a, b);
        im.fine = juce::jmax (a, b);
        im.rapporto = c->frequenza / fc;
    }

    auto* sl = miscela.getWritePointer (0);
    auto* sr = miscela.getWritePointer (1);
    auto rendi = [&] (int da, int a)
    {
        im.bend = bend;
        if (c != nullptr)
            for (auto& v : voci)
                if (v.attiva())
                    v.elabora (*c, im, sl + da, sr + da, a - da);
    };

    // Il clic sulla forma d'onda suona all'inizio del blocco.
    if (c != nullptr && provaGiu.exchange (0) != 0)
        notaOn (im.nota, 0.8f);
    if (provaSu.exchange (0) != 0)
        for (auto& v : voci)
            if (v.attiva() && v.nota == im.nota)
                v.lascia();

    int posizione = 0;
    for (const auto meta : midi)
    {
        auto m = meta.getMessage();
        auto quando = juce::jlimit (0, n, meta.samplePosition);
        if (quando > posizione)
            rendi (posizione, quando);
        posizione = juce::jmax (posizione, quando);

        if (m.isNoteOn())
        {
            if (c != nullptr)
                notaOn (m.getNoteNumber(), m.getFloatVelocity());
        }
        else if (m.isNoteOff())
            notaOff (m.getNoteNumber());
        else if (m.isSustainPedalOn())
            pedale = true;
        else if (m.isSustainPedalOff())
        {
            pedale = false;
            for (auto& v : voci)
                if (v.tenuta)
                {
                    v.tenuta = false;
                    v.lascia();
                }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            tutteSpente();
        else if (m.isPitchWheel())
            bend = 2.0f * (float) (m.getPitchWheelValue() - 8192) / 8192.0f;   // ±2 semitoni
    }
    if (posizione < n)
        rendi (posizione, n);

    // La testina della voce più recente, per l'interfaccia.
    const Voce* recente = nullptr;
    for (auto& v : voci)
        if (v.attiva() && (recente == nullptr || v.ordine > recente->ordine))
            recente = &v;
    testina.store (recente != nullptr && c != nullptr ? (float) (recente->posizione() / c->lunghezza()) : -1.0f);

    guadagno.setTargetValue (juce::Decibels::decibelsToGain (valore (id::volume)));
    auto canali = buffer.getNumChannels();
    float picco = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        auto g = guadagno.getNextValue();
        auto a = sl[i] * g, b = sr[i] * g;
        if (canali >= 2)
        {
            buffer.setSample (0, i, a);
            buffer.setSample (1, i, b);
        }
        else if (canali == 1)
            buffer.setSample (0, i, 0.5f * (a + b));
        picco = juce::jmax (picco, std::abs (a), std::abs (b));
    }
    alza (piccoUscita, picco);
    midi.clear();
}

juce::AudioProcessorEditor* Elaborazione::createEditor()
{
    return new Vista (*this);
}

//==============================================================================
void Elaborazione::getStateInformation (juce::MemoryBlock& dati)
{
    if (auto xml = parametri.copyState().createXml())
        copyXmlToBinary (*xml, dati);
}

void Elaborazione::setStateInformation (const void* dati, int dimensione)
{
    auto xml = getXmlFromBinary (dati, dimensione);
    if (xml == nullptr || ! xml->hasTagName (parametri.state.getType()))
        return;

    parametri.replaceState (juce::ValueTree::fromXml (*xml));
    casellaLibera();

    // Il campione dello stato: si ricarica dal file (se è lo stesso già in memoria, resta).
    auto& stato = parametri.state;
    auto file = stato.getProperty ("file").toString();
    auto inizio = (double) stato.getProperty ("inizioFile", 0.0), durata = (double) stato.getProperty ("durataFile", 0.0);

    if (file.isEmpty())
    {
        if (attuale != nullptr)
            togli();
        return;
    }
    if (attuale != nullptr && attuale->file == juce::File (file)
         && std::abs (attuale->inizioFile - inizio) < 1.0e-6 && std::abs (attuale->durataFile - durata) < 1.0e-6)
        return;

    if (! carica (juce::File (file), inizio, durata))
    {
        // Il file manca: lo stato lo ricorda, così rimettendolo a posto e riaprendo il progetto torna.
        if (attuale != nullptr)
        {
            auto vecchio = attuale;
            const juce::SpinLock::ScopedLockType l (blocco);
            attuale.reset();
        }
        stato.setProperty ("file", file, nullptr);
        stato.setProperty ("inizioFile", inizio, nullptr);
        stato.setProperty ("durataFile", durata, nullptr);
        nomeCampione = descrizione();
    }
}

//==============================================================================
int Elaborazione::getNumPrograms()                              { return (int) std::size (fabbrica); }

const juce::String Elaborazione::getProgramName (int indice)
{
    return juce::isPositiveAndBelow (indice, getNumPrograms()) ? fabbrica[indice].nome : "";
}

void Elaborazione::setCurrentProgram (int indice)
{
    if (juce::isPositiveAndBelow (indice, getNumPrograms()))
        applicaFabbrica (indice);
}

juce::StringArray Elaborazione::presetFabbrica()
{
    juce::StringArray nomi;
    for (auto& p : fabbrica)
        nomi.add (p.nome);
    return nomi;
}

void Elaborazione::applicaFabbrica (int indice)
{
    auto& p = fabbrica[juce::jlimit (0, getNumPrograms() - 1, indice)];
    programma = indice;

    // Un preset è il modo di suonare, non il campione: nota, inizio e fine restano come sono.
    for (auto* parametro : getParameters())
        if (auto* conId = dynamic_cast<juce::RangedAudioParameter*> (parametro))
        {
            auto i = conId->getParameterID();
            if (i != id::nota && i != id::inizio && i != id::fine && i != id::casella && i != id::campione && i != id::accordatura)
                conId->setValueNotifyingHost (conId->getDefaultValue());
        }
    for (auto& v : p.valori)
        preset.imposta (v.id, v.v);
    preset.impostaNome (p.nome);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
