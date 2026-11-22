#include "Elaborazione.h"
#include "Vista.h"

using namespace synth;
using namespace essenza;

namespace
{
    struct Valore { const char* id; float v; };
    struct PresetFabbrica { const char* nome; std::vector<Valore> valori; };   // ciò che non c'è resta al predefinito

    const PresetFabbrica fabbrica[] =
    {
        { "Base", {} },
        { "Basso caldo", { { id::modo, 1 }, { id::forma2, 1 }, { id::semitoni2, -12 }, { id::livello2, 0.6f }, { id::sub, 0.5f },
                           { id::taglio, 380 }, { id::risonanza, 0.25f }, { id::saturazione, 0.4f }, { id::inviluppo, 0.35f },
                           { id::fAttacco, 0.002f }, { id::fDecadimento, 0.25f }, { id::fSostegno, 0.1f }, { id::fRilascio, 0.15f },
                           { id::vAttacco, 0.002f }, { id::vSostegno, 0.9f }, { id::vRilascio, 0.12f }, { id::glide, 0.03f } } },
        { "Basso corto", { { id::modo, 1 }, { id::forma1, 1 }, { id::larghezza, 0.3f }, { id::livello2, 0.0f }, { id::sub, 0.6f },
                           { id::taglio, 250 }, { id::risonanza, 0.5f }, { id::inviluppo, 0.55f }, { id::fDecadimento, 0.18f },
                           { id::fSostegno, 0.0f }, { id::vAttacco, 0.001f }, { id::vDecadimento, 0.4f }, { id::vSostegno, 0.0f },
                           { id::vRilascio, 0.1f } } },
        { "Pad lento",   { { id::fine2, 10 }, { id::unisono, 3 }, { id::allargamento, 18 }, { id::taglio, 900 }, { id::risonanza, 0.15f },
                           { id::inviluppo, 0.3f }, { id::fAttacco, 1.2f }, { id::fDecadimento, 2.0f }, { id::fSostegno, 0.6f },
                           { id::fRilascio, 1.5f }, { id::vAttacco, 1.0f }, { id::vDecadimento, 1.5f }, { id::vSostegno, 0.85f },
                           { id::vRilascio, 2.0f }, { id::lfoVelocita, 0.3f }, { id::lfoFiltro, 3 }, { id::chorus, 0.5f } } },
        { "Archi",       { { id::fine2, 12 }, { id::unisono, 2 }, { id::allargamento, 20 }, { id::filtro, 1 }, { id::taglio, 3500 },
                           { id::risonanza, 0.1f }, { id::inviluppo, 0.15f }, { id::vAttacco, 0.25f }, { id::vDecadimento, 0.5f },
                           { id::vSostegno, 0.9f }, { id::vRilascio, 0.6f }, { id::lfoVelocita, 5.5f }, { id::lfoIntonazione, 8 },
                           { id::chorus, 0.6f } } },
        { "Lead",        { { id::modo, 2 }, { id::forma1, 1 }, { id::larghezza, 0.4f }, { id::semitoni2, 12 }, { id::livello2, 0.4f },
                           { id::taglio, 1800 }, { id::risonanza, 0.35f }, { id::saturazione, 0.5f }, { id::inviluppo, 0.45f },
                           { id::fDecadimento, 0.3f }, { id::fSostegno, 0.4f }, { id::glide, 0.08f }, { id::vAttacco, 0.003f },
                           { id::vSostegno, 1.0f }, { id::vRilascio, 0.2f }, { id::lfoVelocita, 5.5f }, { id::ruota, 40 } } },
        { "Pizzicato",   { { id::forma2, 1 }, { id::semitoni2, 12 }, { id::livello2, 0.3f }, { id::taglio, 600 }, { id::risonanza, 0.3f },
                           { id::inviluppo, 0.7f }, { id::fAttacco, 0.001f }, { id::fDecadimento, 0.25f }, { id::fSostegno, 0.0f },
                           { id::fRilascio, 0.25f }, { id::vAttacco, 0.001f }, { id::vDecadimento, 0.6f }, { id::vSostegno, 0.0f },
                           { id::vRilascio, 0.4f }, { id::chorus, 0.3f } } },
        { "Organetto",   { { id::forma1, 3 }, { id::forma2, 3 }, { id::semitoni2, 12 }, { id::fine2, 0 }, { id::livello2, 0.6f },
                           { id::sub, 0.4f }, { id::filtro, 1 }, { id::taglio, 8000 }, { id::risonanza, 0.0f }, { id::inviluppo, 0.0f },
                           { id::vAttacco, 0.005f }, { id::vDecadimento, 0.1f }, { id::vSostegno, 1.0f }, { id::vRilascio, 0.08f },
                           { id::lfoVelocita, 6.0f }, { id::lfoVolume, 0.15f }, { id::chorus, 0.3f } } },
        { "Campana",     { { id::forma1, 2 }, { id::forma2, 3 }, { id::semitoni2, 19 }, { id::fine2, 0 }, { id::livello2, 0.5f },
                           { id::filtro, 1 }, { id::taglio, 6000 }, { id::risonanza, 0.0f }, { id::inviluppo, 0.0f },
                           { id::vAttacco, 0.001f }, { id::vDecadimento, 1.8f }, { id::vSostegno, 0.0f }, { id::vRilascio, 1.5f } } },
    };

    juce::NormalisableRange<float> logaritmica (float da, float a)
    {
        return { da, a,
                 [] (float x0, float x1, float x) { return x0 * std::pow (x1 / x0, x); },
                 [] (float x0, float x1, float y) { return std::log (y / x0) / std::log (x1 / x0); } };
    }

    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;

        auto testi = [] (std::function<String (float)> mostra, Unita unita)
        {
            return AudioParameterFloatAttributes()
                .withStringFromValueFunction ([mostra] (float v, int) { return mostra (v); })
                .withValueFromStringFunction ([unita] (const String& t) { return daTesto (t, unita); });
        };
        auto perCento = testi ([] (float v) { return String (roundToInt (v * 100.0f)) + " %"; }, Unita::percento);
        auto perCentoSegno = testi ([] (float v) { auto n = roundToInt (v * 100.0f); return (n > 0 ? "+" : "") + String (n) + " %"; }, Unita::percento);
        auto tempi = testi ([] (float v) { return tempo (v); }, Unita::secondi);
        auto frequenze = testi ([] (float v) { return hertz (v); }, Unita::hertz);
        auto cent = testi ([] (float v) { auto n = roundToInt (v); return (n > 0 ? "+" : "") + String (n) + " cent"; }, Unita::nessuna);
        auto semitoni = testi ([] (float v) { return numero (v, 1) + " st"; }, Unita::nessuna);
        auto dB = testi ([] (float v) { return decibel (v, 1, true); }, Unita::nessuna);

        auto reale = [&p] (const char* i, const char* nome, NormalisableRange<float> r, float predefinito, AudioParameterFloatAttributes a)
        {
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { i, 1 }, String::fromUTF8 (nome), r, predefinito, a));
        };
        auto scelta = [&p] (const char* i, const char* nome, StringArray elenco, int predefinito)
        {
            p.add (std::make_unique<AudioParameterChoice> (ParameterID { i, 1 }, String::fromUTF8 (nome), elenco, predefinito));
        };
        auto intero = [&p] (const char* i, const char* nome, int da, int a, int predefinito, std::function<String (int)> mostra)
        {
            p.add (std::make_unique<AudioParameterInt> (ParameterID { i, 1 }, String::fromUTF8 (nome), da, a, predefinito,
                       AudioParameterIntAttributes().withStringFromValueFunction ([mostra] (int v, int) { return mostra (v); })
                                                    .withValueFromStringFunction ([] (const String& t) { return roundToInt (daTesto (t, Unita::nessuna)); })));
        };
        auto tempoRange = logaritmica (0.001f, 10.0f);

        scelta (id::forma1, "Forma 1", formeOscillatore(), 0);
        scelta (id::forma2, "Forma 2", formeOscillatore(), 0);
        intero (id::semitoni2, "Semitoni 2", -24, 24, 0, [] (int v) { return (v > 0 ? "+" : "") + String (v) + " st"; });
        reale (id::fine2, "Fine 2", { -50.0f, 50.0f, 1.0f }, 7.0f, cent);
        reale (id::larghezza, "Larghezza impulso", { 0.05f, 0.95f }, 0.5f, perCento);
        reale (id::livello1, "Livello 1", { 0.0f, 1.0f }, 1.0f, perCento);
        reale (id::livello2, "Livello 2", { 0.0f, 1.0f }, 0.5f, perCento);
        reale (id::sub, "Sub", { 0.0f, 1.0f }, 0.0f, perCento);
        reale (id::rumore, "Rumore", { 0.0f, 1.0f }, 0.0f, perCento);

        scelta (id::filtro, "Filtro", tipiFiltro(), 0);
        reale (id::taglio, "Taglio", logaritmica (20.0f, 20000.0f), 2000.0f, frequenze);
        reale (id::risonanza, "Risonanza", { 0.0f, 1.0f }, 0.2f, perCento);
        reale (id::saturazione, "Saturazione", { 0.0f, 1.0f }, 0.0f, perCento);
        reale (id::inviluppo, "Inviluppo filtro", { -1.0f, 1.0f }, 0.4f, perCentoSegno);
        reale (id::tastiera, "Tastiera", { 0.0f, 1.0f }, 0.5f, perCento);
        reale (id::velFiltro, "Velocity filtro", { 0.0f, 1.0f }, 0.3f, perCento);

        reale (id::fAttacco, "Attacco filtro", tempoRange, 0.005f, tempi);
        reale (id::fDecadimento, "Decadimento filtro", tempoRange, 0.4f, tempi);
        reale (id::fSostegno, "Sostegno filtro", { 0.0f, 1.0f }, 0.3f, perCento);
        reale (id::fRilascio, "Rilascio filtro", tempoRange, 0.3f, tempi);
        reale (id::vAttacco, "Attacco", tempoRange, 0.005f, tempi);
        reale (id::vDecadimento, "Decadimento", tempoRange, 0.3f, tempi);
        reale (id::vSostegno, "Sostegno", { 0.0f, 1.0f }, 0.8f, perCento);
        reale (id::vRilascio, "Rilascio", tempoRange, 0.3f, tempi);
        reale (id::velVolume, "Velocity volume", { 0.0f, 1.0f }, 0.5f, perCento);

        scelta (id::lfoForma, "Forma LFO", formeLfo(), 0);
        scelta (id::lfoSincro, "Tempo LFO", sincroLfo(), 0);
        reale (id::lfoVelocita, "Velocità LFO", logaritmica (0.05f, 20.0f), 5.0f,
               testi ([] (float v) { return numero (v, v < 1.0f ? 2 : 1) + " Hz"; }, Unita::hertz));
        reale (id::lfoIntonazione, "LFO intonazione", { 0.0f, 100.0f, 1.0f }, 0.0f, cent);
        reale (id::lfoFiltro, "LFO filtro", { 0.0f, 24.0f }, 0.0f, semitoni);
        reale (id::lfoLarghezza, "LFO larghezza", { 0.0f, 1.0f }, 0.0f, perCento);
        reale (id::lfoVolume, "LFO volume", { 0.0f, 1.0f }, 0.0f, perCento);

        scelta (id::modo, "Modo", modiVoci(), 0);
        reale (id::glide, "Glide", { 0.0f, 2.0f, 0.0f, 0.4f }, 0.0f, tempi);
        intero (id::unisono, "Unisono", 1, unisonoMassimo, 1, [] (int v) { return String (v) + (v == 1 ? " voce" : " voci"); });
        reale (id::allargamento, "Allargamento", { 0.0f, 50.0f, 1.0f }, 15.0f, cent);
        reale (id::ruota, "Ruota vibrato", { 0.0f, 100.0f, 1.0f }, 30.0f, cent);
        reale (id::chorus, "Chorus", { 0.0f, 1.0f }, 0.0f, perCento);
        reale (id::volume, "Volume", { -24.0f, 6.0f, 0.1f }, 0.0f, dB);
        return p;
    }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withOutput ("Uscita", juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "Synth", creaParametri())
{
    preset.impostaNome (fabbrica[0].nome);
}

bool Elaborazione::isBusesLayoutSupported (const BusesLayout& layout) const
{
    auto uscita = layout.getMainOutputChannelSet();
    return uscita == juce::AudioChannelSet::mono() || uscita == juce::AudioChannelSet::stereo();
}

void Elaborazione::prepareToPlay (double frequenza, int blocco)
{
    fc = frequenza;
    im.fc = fc;
    miscela.setSize (2, juce::jmax (1, blocco));

    chorus.prepare ({ fc, (juce::uint32) juce::jmax (1, blocco), 2 });
    chorus.setRate (0.6f);
    chorus.setDepth (0.25f);
    chorus.setCentreDelay (7.0f);
    chorus.setFeedback (0.0f);
    chorus.reset();

    guadagno.reset (fc, 0.02);
    guadagno.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::volume)));

    for (auto& v : vociSynth)
        v.ferma();
    premute.clearQuick();
    premute.ensureStorageAllocated (128);
}

void Elaborazione::impostazioni (int campioni)
{
    juce::ignoreUnused (campioni);
    im.forma1 = (int) valore (id::forma1);
    im.forma2 = (int) valore (id::forma2);
    im.semitoni2 = valore (id::semitoni2);
    im.fine2 = valore (id::fine2);
    im.larghezza = valore (id::larghezza);
    im.livello1 = valore (id::livello1);
    im.livello2 = valore (id::livello2);
    im.sub = valore (id::sub);
    im.rumore = valore (id::rumore);

    im.filtro = (int) valore (id::filtro);
    im.taglio = valore (id::taglio);
    im.k = 1.414f * (1.0f - 0.96f * valore (id::risonanza));
    im.saturazione = valore (id::saturazione);
    im.spinta = 1.0f + 5.0f * im.saturazione;
    im.normaSpinta = 1.0f / std::tanh (im.spinta);
    im.inviluppo = valore (id::inviluppo);
    im.tastiera = valore (id::tastiera);
    im.velFiltro = valore (id::velFiltro);
    im.velVolume = valore (id::velVolume);

    im.eFiltro = Inviluppo::calcola (valore (id::fAttacco), valore (id::fDecadimento), valore (id::fSostegno), valore (id::fRilascio), fc);
    im.eVolume = Inviluppo::calcola (valore (id::vAttacco), valore (id::vDecadimento), valore (id::vSostegno), valore (id::vRilascio), fc);

    im.unisono = juce::jlimit (1, unisonoMassimo, (int) valore (id::unisono));
    im.allargamento = valore (id::allargamento);

    auto glide = valore (id::glide);
    im.glideCoeff = glide < 0.001f ? 1.0f : (float) (1.0 - std::exp (-16.0 * 4.6 / (glide * fc)));
}

void Elaborazione::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals senzaDenormali;

    auto n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0)
        return;
    if (miscela.getNumSamples() < n)
        miscela.setSize (2, n, false, false, true);
    miscela.clear();

    auto modo = (int) valore (id::modo);
    if (modo != modoAttuale)
    {
        for (auto& v : vociSynth)
            v.ferma();
        premute.clearQuick();
        modoAttuale = modo;
    }
    impostazioni (n);

    // L'LFO: libero, oppure a tempo (agganciato alla posizione del brano quando suona).
    auto forma = (int) valore (id::lfoForma);
    auto sincro = (int) valore (id::lfoSincro);
    auto velocitaLfo = (double) valore (id::lfoVelocita);
    if (sincro > 0)
    {
        auto bpm = 120.0;
        if (auto* testina = getPlayHead())
            if (auto pos = testina->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                    if (auto ppq = pos->getPpqPosition())
                        faseLfo = std::fmod (*ppq / battitiLfo (sincro), 1.0);
            }
        velocitaLfo = bpm / 60.0 / battitiLfo (sincro);
    }
    auto vibrato = valore (id::lfoIntonazione), ruotaCent = valore (id::ruota);
    auto lfoFiltro = valore (id::lfoFiltro), lfoLarghezza = valore (id::lfoLarghezza), lfoVolume = valore (id::lfoVolume);

    auto* l = miscela.getWritePointer (0);
    auto* r = miscela.getWritePointer (1);

    auto rendi = [&] (int da, int a)
    {
        constexpr int passo = 32;   // le modulazioni globali si aggiornano ogni 32 campioni
        for (int i = da; i < a; i += passo)
        {
            auto quanti = juce::jmin (passo, a - i);
            auto p = (float) faseLfo;
            switch (forma)
            {
                case 0:  valoreLfo = std::sin (juce::MathConstants<float>::twoPi * p); break;
                case 1:  valoreLfo = 1.0f - 4.0f * std::abs (p - 0.5f); break;
                case 2:  valoreLfo = 2.0f * p - 1.0f; break;
                case 3:  valoreLfo = p < 0.5f ? 1.0f : -1.0f; break;
                default: valoreLfo = casualeLfo; break;
            }
            faseLfo += velocitaLfo * quanti / fc;
            if (faseLfo >= 1.0)
            {
                faseLfo -= std::floor (faseLfo);
                casualeLfo = casuale.nextFloat() * 2.0f - 1.0f;
            }

            im.semitoniGlobali = bend * 2.0f + valoreLfo * (vibrato + ruotaCent * ruota) * 0.01f;
            im.semitoniFiltro = valoreLfo * lfoFiltro;
            im.larghezzaLfo = valoreLfo * lfoLarghezza * 0.45f;
            im.tremolo = 1.0f - lfoVolume * 0.5f * (1.0f - valoreLfo);

            for (auto& v : vociSynth)
                if (v.suona())
                    v.elabora (im, l + i, r + i, quanti);
        }
    };

    int posizione = 0;
    for (const auto meta : midi)
    {
        auto quando = juce::jlimit (0, n, meta.samplePosition);
        if (quando > posizione)
            rendi (posizione, quando);
        posizione = juce::jmax (posizione, quando);
        evento (meta.getMessage());
    }
    if (posizione < n)
        rendi (posizione, n);

    // Le voci finite tornano libere.
    int attive = 0;
    for (auto& v : vociSynth)
        if (v.suona()) ++attive;
    vociAttive.store (attive);

    auto mixChorus = valore (id::chorus);
    if (mixChorus > 0.001f)
    {
        chorus.setMix (mixChorus * 0.5f);
        auto blocco = juce::dsp::AudioBlock<float> (miscela).getSubBlock (0, (size_t) n);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (blocco));
    }

    guadagno.setTargetValue (juce::Decibels::decibelsToGain (valore (id::volume)));
    auto canali = buffer.getNumChannels();
    float picco = 0.0f;
    auto testa = testaTraccia.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        auto g = guadagno.getNextValue();
        auto sl = l[i] * g, sr = r[i] * g;
        if (canali >= 2)
        {
            buffer.setSample (0, i, sl);
            buffer.setSample (1, i, sr);
        }
        else if (canali == 1)
            buffer.setSample (0, i, 0.5f * (sl + sr));
        picco = juce::jmax (picco, std::abs (sl), std::abs (sr));
        traccia[testa].store (sl, std::memory_order_relaxed);
        testa = (testa + 1) % lunghezzaTraccia;
    }
    testaTraccia.store (testa, std::memory_order_release);
    alza (piccoUscita, picco);
    midi.clear();
}

//==============================================================================
void Elaborazione::evento (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        notaOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        notaOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isControllerOfType (1))
        ruota = (float) m.getControllerValue() / 127.0f;
    else if (m.isSustainPedalOn())
        pedale = true;
    else if (m.isSustainPedalOff())
    {
        pedale = false;
        for (auto& v : vociSynth)
            if (v.tenuta)
            {
                v.tenuta = false;
                if (! v.tasto) v.lascia();
            }
    }
    else if (m.isAllSoundOff())
    {
        for (auto& v : vociSynth) v.ferma();
        premute.clearQuick();
    }
    else if (m.isAllNotesOff())
    {
        for (auto& v : vociSynth) { v.tenuta = false; v.lascia(); }
        premute.clearQuick();
    }
}

void Elaborazione::notaOn (int nota, float velocita)
{
    auto partenza = valore (id::glide) >= 0.001f ? ultimaNota : (float) nota;

    if (modoAttuale != 0)
    {
        premute.removeAllInstancesOf (nota);
        premute.add (nota);
        suonaMono (nota, velocita, modoAttuale == 1 || premute.size() == 1);
    }
    else
    {
        Voce* scelta = nullptr;
        for (auto& v : vociSynth)   // la stessa nota riparte sulla sua voce
            if (v.suona() && v.nota == nota) { scelta = &v; break; }
        if (scelta == nullptr)
            for (auto& v : vociSynth)
                if (! v.suona()) { scelta = &v; break; }
        if (scelta == nullptr)      // tutte occupate: la più vecchia tra quelle rilasciate, poi la più vecchia in assoluto
            for (int giro = 0; giro < 2 && scelta == nullptr; ++giro)
                for (auto& v : vociSynth)
                    if ((giro == 1 || ! v.tasto) && (scelta == nullptr || v.eta < scelta->eta))
                        scelta = &v;

        scelta->parti (nota, velocita, partenza, true);
        scelta->eta = ++contatore;
    }
    ultimaNota = (float) nota;
}

void Elaborazione::suonaMono (int nota, float velocita, bool daCapo)
{
    auto& v = vociSynth[0];
    auto partenza = valore (id::glide) >= 0.001f ? ultimaNota : (float) nota;
    v.parti (nota, velocita, partenza, daCapo);
}

void Elaborazione::notaOff (int nota)
{
    if (modoAttuale != 0)
    {
        premute.removeAllInstancesOf (nota);
        auto& v = vociSynth[0];
        if (v.nota != nota || ! v.tasto)
            return;
        if (! premute.isEmpty())
        {
            // Torna alla nota ancora tenuta, senza ripartire.
            v.cambiaNota (premute.getLast());
            ultimaNota = (float) premute.getLast();
        }
        else if (pedale) { v.tasto = false; v.tenuta = true; }
        else             v.lascia();
        return;
    }

    for (auto& v : vociSynth)
        if (v.nota == nota && v.tasto)
        {
            if (pedale) { v.tasto = false; v.tenuta = true; }
            else        v.lascia();
        }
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
    if (auto xml = getXmlFromBinary (dati, dimensione))
        if (xml->hasTagName (parametri.state.getType()))
            parametri.replaceState (juce::ValueTree::fromXml (*xml));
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

    // Prima tutto al predefinito, poi le differenze del preset.
    for (auto* parametro : getParameters())
        if (auto* conId = dynamic_cast<juce::RangedAudioParameter*> (parametro))
            conId->setValueNotifyingHost (conId->getDefaultValue());
    for (auto& v : p.valori)
        preset.imposta (v.id, v.v);
    preset.impostaNome (p.nome);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
