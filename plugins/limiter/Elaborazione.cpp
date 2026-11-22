#include "Elaborazione.h"
#include "Vista.h"

using namespace limiter;
using namespace essenza;

namespace
{
    struct PresetFabbrica
    {
        const char* nome;
        float ingresso, tetto, rilascio;
    };

    const PresetFabbrica fabbrica[] =
    {
        { "Sicurezza",       0.0f, -0.3f, 0.050f },
        { "Master morbido",  3.0f, -1.0f, 0.200f },
        { "Master forte",    6.0f, -1.0f, 0.080f },
        { "Streaming",       2.0f, -1.5f, 0.150f },
    };

    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;
        auto& v = fabbrica[0];

        auto testoPiu = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return decibel (x, 1, true); })
                                                       .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoFs  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return numero (x, 1) + " dBFS"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoMs  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x * 1000.0f)) + " ms"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::secondi));

        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::ingresso, 1 }, "Ingresso", NormalisableRange<float> (0.0f, 24.0f, 0.1f), v.ingresso, testoPiu));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::tetto, 1 }, "Tetto", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), v.tetto, testoFs));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::rilascio, 1 }, "Rilascio",
                                                      NormalisableRange<float> (0.001f, 1.0f,
                                                          [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                                                          [] (float a, float b, float y) { return std::log (y / a) / std::log (b / a); }),
                                                      v.rilascio, testoMs));
        return p;
    }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withInput  ("Ingresso", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "Limiter", creaParametri())
{
    preset.impostaNome (fabbrica[0].nome);
}

bool Elaborazione::isBusesLayoutSupported (const BusesLayout& layout) const
{
    auto uscita = layout.getMainOutputChannelSet();
    if (uscita != juce::AudioChannelSet::mono() && uscita != juce::AudioChannelSet::stereo())
        return false;
    return layout.getMainInputChannelSet() == uscita;
}

void Elaborazione::prepareToPlay (double frequenza, int)
{
    fc = frequenza;
    finestra = juce::jmax (2, juce::roundToInt (anticipo * fc) + 1);

    // L'audio esce in ritardo di finestra - 1 campioni: è quello che serve perché la media resti sotto ogni richiesta.
    richieste.assign ((size_t) finestra, 1.0f);
    rilasciati.assign ((size_t) finestra, 1.0f);
    ritardoL.assign ((size_t) finestra - 1, 0.0f);
    ritardoR.assign ((size_t) finestra - 1, 0.0f);
    posizione = posizioneRitardo = 0;
    somma = finestra;
    ultimo = 1.0f;
    setLatencySamples (finestra - 1);

    spinta.reset (fc, 0.02);
    spinta.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::ingresso)));
}

void Elaborazione::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals senzaDenormali;

    auto n = buffer.getNumSamples();
    auto canali = juce::jmin (2, getTotalNumInputChannels());
    for (auto c = canali; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (canali == 0 || n == 0)
        return;

    auto tetto = juce::Decibels::decibelsToGain (valore (id::tetto));
    auto kRilascio = (float) std::exp (-1.0 / (juce::jmax (0.001f, valore (id::rilascio)) * fc));
    spinta.setTargetValue (juce::Decibels::decibelsToGain (valore (id::ingresso)));

    auto* l = buffer.getWritePointer (0);
    auto* r = canali > 1 ? buffer.getWritePointer (1) : nullptr;
    auto ritardo = (int) ritardoL.size();
    float massimoIngresso = 0.0f, massimoUscita = 0.0f, minimoGuadagno = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        auto s = spinta.getNextValue();
        auto xl = l[i] * s;
        auto xr = r != nullptr ? r[i] * s : 0.0f;
        auto picco = juce::jmax (std::abs (xl), std::abs (xr));
        massimoIngresso = juce::jmax (massimoIngresso, picco);

        // 1. Il guadagno che questo campione richiede, e il minimo sulla finestra.
        richieste[(size_t) posizione] = picco > tetto ? tetto / picco : 1.0f;
        auto minimo = 1.0f;
        for (auto v : richieste)
            minimo = juce::jmin (minimo, v);

        // 2. Il rilascio: risale piano, ma mai sopra il minimo richiesto.
        ultimo = juce::jmin (minimo, ultimo + (1.0f - kRilascio) * (1.0f - ultimo));

        // 3. La media sulla finestra: la discesa comincia prima del picco.
        somma += ultimo - rilasciati[(size_t) posizione];
        rilasciati[(size_t) posizione] = ultimo;
        posizione = (posizione + 1) % finestra;
        auto guadagno = (float) (somma / finestra);
        minimoGuadagno = juce::jmin (minimoGuadagno, guadagno);

        // 4. L'audio in ritardo, con il guadagno. Il taglio finale è solo una cintura di sicurezza per gli arrotondamenti.
        auto yl = ritardoL[(size_t) posizioneRitardo] * guadagno;
        auto yr = ritardoR[(size_t) posizioneRitardo] * guadagno;
        ritardoL[(size_t) posizioneRitardo] = xl;
        ritardoR[(size_t) posizioneRitardo] = xr;
        posizioneRitardo = (posizioneRitardo + 1) % ritardo;

        l[i] = juce::jlimit (-tetto, tetto, yl);
        if (r != nullptr)
            r[i] = juce::jlimit (-tetto, tetto, yr);
        massimoUscita = juce::jmax (massimoUscita, std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f);
    }

    // Ogni tanto si rifà la somma da capo, perché gli errori di arrotondamento non si accumulino.
    somma = 0.0;
    for (auto v : rilasciati)
        somma += v;

    alza (piccoIngresso, massimoIngresso);
    alza (piccoUscita, massimoUscita);
    alza (riduzione, -juce::Decibels::gainToDecibels (minimoGuadagno, -100.0f));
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

    preset.imposta (id::ingresso, p.ingresso);
    preset.imposta (id::tetto, p.tetto);
    preset.imposta (id::rilascio, p.rilascio);
    preset.impostaNome (p.nome);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
