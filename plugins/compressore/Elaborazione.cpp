#include "Elaborazione.h"
#include "Vista.h"

using namespace compressore;

namespace
{
    struct PresetFabbrica
    {
        const char* nome;
        float soglia, rapporto, ginocchio, attacco, rilascio, guadagno, mix;
    };

    // Attacco e rilascio in secondi.
    const PresetFabbrica fabbrica[] =
    {
        { "Voce",                -18.0f, 3.0f,  6.0f, 0.005f, 0.120f, 4.0f, 1.0f },
        { "Pianoforte",          -16.0f, 2.0f,  8.0f, 0.015f, 0.250f, 2.0f, 1.0f },
        { "Basso",               -20.0f, 4.0f,  6.0f, 0.010f, 0.150f, 5.0f, 1.0f },
        { "Batteria parallela",  -30.0f, 6.0f,  3.0f, 0.002f, 0.080f, 6.0f, 0.4f },
        { "Colla del bus",       -12.0f, 2.0f,  6.0f, 0.030f, 0.200f, 2.0f, 1.0f },
        { "Morbido",             -24.0f, 1.5f, 10.0f, 0.020f, 0.300f, 3.0f, 1.0f },
    };

    // I valori di partenza sono quelli del primo preset, "Voce".
    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;
        auto& v = fabbrica[0];

        auto testoDb  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return decibel (x, 1); })
                                                               .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoPiu = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return decibel (x, 1, true); })
                                                       .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoR   = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return numero (x, x < 10.0f ? 1 : 0) + ":1"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoMs  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int)
                            { return x < 0.01f ? numero (x * 1000.0f, 1) + " ms" : String (roundToInt (x * 1000.0f)) + " ms"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::secondi));
        auto percento = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (roundToInt (x * 100.0f)) + " %"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::percento));

        auto logaritmica = [] (float minimo, float massimo)
        {
            return NormalisableRange<float> (minimo, massimo,
                [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                [] (float a, float b, float y) { return std::log (y / a) / std::log (b / a); });
        };

        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::soglia, 1 }, "Soglia", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), v.soglia, testoDb));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::rapporto, 1 }, "Rapporto", logaritmica (1.0f, 20.0f), v.rapporto, testoR));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::ginocchio, 1 }, "Ginocchio", NormalisableRange<float> (0.0f, 12.0f, 0.1f), v.ginocchio, testoDb));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::attacco, 1 }, "Attacco", logaritmica (0.0001f, 0.1f), v.attacco, testoMs));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::rilascio, 1 }, "Rilascio", logaritmica (0.01f, 1.0f), v.rilascio, testoMs));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::guadagno, 1 }, "Guadagno", NormalisableRange<float> (0.0f, 24.0f, 0.1f), v.guadagno, testoPiu));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f, 0.01f), v.mix, percento));
        return p;
    }

    float coefficiente (float secondi, double fc)   { return (float) std::exp (-1.0 / (juce::jmax (1.0e-5f, secondi) * fc)); }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withInput  ("Ingresso", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "Compressore", creaParametri())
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
    inviluppo = 0.0f;
    compenso.reset (fc, 0.02);
    compenso.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::guadagno)));
    mix.reset (fc, 0.02);
    mix.setCurrentAndTargetValue (valore (id::mix));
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

    auto soglia = valore (id::soglia), rapporto = valore (id::rapporto), ginocchio = valore (id::ginocchio);
    auto kAttacco = coefficiente (valore (id::attacco), fc), kRilascio = coefficiente (valore (id::rilascio), fc);
    compenso.setTargetValue (juce::Decibels::decibelsToGain (valore (id::guadagno)));
    mix.setTargetValue (valore (id::mix));

    auto* l = buffer.getWritePointer (0);
    auto* r = canali > 1 ? buffer.getWritePointer (1) : nullptr;
    float picco = 0.0f, massimaRiduzione = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        auto livello = juce::jmax (std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f);
        picco = juce::jmax (picco, livello);

        auto ingressoDb = 20.0f * std::log10 (juce::jmax (livello, 1.0e-6f));
        auto voluta = ingressoDb - uscitaDb (ingressoDb, soglia, rapporto, ginocchio);

        // Più riduzione: si scende con l'attacco. Meno: si risale con il rilascio.
        auto k = voluta > inviluppo ? kAttacco : kRilascio;
        inviluppo = k * inviluppo + (1.0f - k) * voluta;
        massimaRiduzione = juce::jmax (massimaRiduzione, inviluppo);

        auto m = mix.getNextValue();
        auto g = (1.0f - m) + m * juce::Decibels::decibelsToGain (-inviluppo) * compenso.getNextValue();
        l[i] *= g;
        if (r != nullptr)
            r[i] *= g;
    }

    essenza::alza (piccoIngresso, picco);
    essenza::alza (riduzione, massimaRiduzione);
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

    preset.imposta (id::soglia, p.soglia);
    preset.imposta (id::rapporto, p.rapporto);
    preset.imposta (id::ginocchio, p.ginocchio);
    preset.imposta (id::attacco, p.attacco);
    preset.imposta (id::rilascio, p.rilascio);
    preset.imposta (id::guadagno, p.guadagno);
    preset.imposta (id::mix, p.mix);
    preset.impostaNome (p.nome);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
