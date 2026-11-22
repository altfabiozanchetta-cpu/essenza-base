#include "Elaborazione.h"
#include "Vista.h"

using namespace riverbero;

namespace
{
    // I valori di partenza sono quelli del preset "Voce", il primo.
    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;

        auto percento = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::percento));
        auto testoHz  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return hertz (v); })
                                                       .withValueFromStringFunction (leggiCome (Unita::hertz));
        auto testoMs  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 1000.0f)) + " ms"; })
                                                       .withValueFromStringFunction (leggiCome (Unita::secondi));

        auto logaritmica = [] (float minimo, float massimo)
        {
            return NormalisableRange<float> (minimo, massimo,
                [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
        };

        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::dimensione, 1 }, "Dimensione", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f, percento));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::smorzamento, 1 }, "Smorzamento", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f, percento));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::larghezza, 1 }, "Larghezza", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f, percento));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::preRitardo, 1 }, "Pre-ritardo",
                                                      NormalisableRange<float> (0.0f, preRitardoMassimo, 0.001f, 0.6f), 0.04f, testoMs));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::tagliaBassi, 1 }, "Taglio bassi", logaritmica (20.0f, 1000.0f), 200.0f, testoHz));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::tagliaAlti, 1 }, "Taglio alti", logaritmica (1000.0f, 20000.0f), 8000.0f, testoHz));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.2f, percento));
        return p;
    }

    struct PresetFabbrica
    {
        const char* nome;
        float dimensione, smorzamento, larghezza, preRitardo, tagliaBassi, tagliaAlti, mix;
    };

    const PresetFabbrica fabbrica[] =
    {
        { "Voce",            0.55f, 0.45f, 1.00f, 0.040f, 200.0f,  8000.0f, 0.20f },
        { "Pianoforte",      0.65f, 0.35f, 1.00f, 0.020f, 120.0f, 10000.0f, 0.22f },
        { "Stanza",          0.35f, 0.50f, 0.80f, 0.010f, 150.0f,  9000.0f, 0.18f },
        { "Sala",            0.80f, 0.30f, 1.00f, 0.030f, 100.0f, 12000.0f, 0.25f },
        { "Scuro",           0.70f, 0.70f, 0.90f, 0.015f, 150.0f,  4500.0f, 0.22f },
        { "Bus (solo eco)",  0.60f, 0.45f, 1.00f, 0.025f, 150.0f,  9000.0f, 1.00f },
    };

    // Asciutto pieno fino a metà, poi cala; il riverbero cresce fino a metà, poi resta pieno.
    float asciutto (float m)   { return juce::jmin (1.0f, 2.0f * (1.0f - m)); }
    float bagnato (float m)    { return juce::jmin (1.0f, 2.0f * m); }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withInput  ("Ingresso", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "Riverbero", creaParametri())
{
    preset.impostaNome (fabbrica[0].nome);
}

bool Elaborazione::isBusesLayoutSupported (const BusesLayout& layout) const
{
    // Mono, stereo, e anche mono che entra e stereo che esce: l'apertura è il motivo per usarlo.
    auto ingresso = layout.getMainInputChannelSet(), uscita = layout.getMainOutputChannelSet();
    auto valido = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    return valido (ingresso) && valido (uscita) && ingresso.size() <= uscita.size();
}

double Elaborazione::getTailLengthSeconds() const
{
    return coda (valore (id::dimensione), valore (id::smorzamento)) + valore (id::preRitardo);
}

void Elaborazione::prepareToPlay (double frequenza, int blocco)
{
    fc = frequenza;
    motore.setSampleRate (fc);
    motore.reset();

    ritardo.setSize (2, (int) (preRitardoMassimo * fc) + 2);
    ritardo.clear();
    umido.setSize (2, juce::jmax (blocco, 512));
    scrittura = 0;

    tagliaBassi.azzera();
    tagliaAlti.azzera();
    ultimiTagli[0] = ultimiTagli[1] = 0.0f;

    mix.reset (fc, 0.03);
    mix.setCurrentAndTargetValue (valore (id::mix));
    campioniRitardo.reset (fc, 0.05);
    campioniRitardo.setCurrentAndTargetValue (valore (id::preRitardo) * (float) fc);
}

void Elaborazione::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals senzaDenormali;

    auto n = buffer.getNumSamples();
    auto ingressi = juce::jmin (2, getTotalNumInputChannels());
    auto uscite = juce::jmin (2, getTotalNumOutputChannels());
    if (ingressi == 0 || n == 0)
        return;

    if (umido.getNumSamples() < n)
        umido.setSize (2, n, false, false, true);

    // Parametri: il motore li ammorbidisce da sé, i filtri si ricalcolano solo se cambiano.
    juce::Reverb::Parameters p;
    p.roomSize   = valore (id::dimensione);
    p.damping    = valore (id::smorzamento);
    p.width      = valore (id::larghezza);
    p.wetLevel   = 1.0f;   // misurato col rumore rosa: a mix 100 % il riverbero suona forte quanto l'asciutto
    p.dryLevel   = 0.0f;
    p.freezeMode = 0.0f;
    motore.setParameters (p);

    auto basso = valore (id::tagliaBassi), alto = valore (id::tagliaAlti);
    if (basso != ultimiTagli[0]) { tagliaBassi.imposta (true, basso, fc); ultimiTagli[0] = basso; }
    if (alto != ultimiTagli[1])  { tagliaAlti.imposta (false, alto, fc);  ultimiTagli[1] = alto; }

    mix.setTargetValue (valore (id::mix));
    campioniRitardo.setTargetValue (valore (id::preRitardo) * (float) fc);

    // 1. Pre-ritardo.
    auto* sinistro = buffer.getReadPointer (0);
    auto* destro = buffer.getReadPointer (ingressi > 1 ? 1 : 0);
    auto lunghezza = ritardo.getNumSamples();
    auto* rl = ritardo.getWritePointer (0);
    auto* rr = ritardo.getWritePointer (1);
    auto* ul = umido.getWritePointer (0);
    auto* ur = umido.getWritePointer (1);

    for (int i = 0; i < n; ++i)
    {
        rl[scrittura] = sinistro[i];
        rr[scrittura] = destro[i];
        auto lettura = scrittura - juce::roundToInt (campioniRitardo.getNextValue());
        if (lettura < 0)
            lettura += lunghezza;
        ul[i] = rl[lettura];
        ur[i] = rr[lettura];
        if (++scrittura >= lunghezza)
            scrittura = 0;
    }

    // 2. Riverbero e colore.
    motore.processStereo (ul, ur, n);
    for (int i = 0; i < n; ++i)
    {
        ul[i] = tagliaAlti.processa (0, tagliaBassi.processa (0, ul[i]));
        ur[i] = tagliaAlti.processa (1, tagliaBassi.processa (1, ur[i]));
    }

    // 3. Mix.
    auto* l = buffer.getWritePointer (0);
    auto* r = uscite > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        auto m = mix.getNextValue();
        auto a = asciutto (m), b = bagnato (m);
        auto dl = l[i];
        auto dr = ingressi > 1 ? r[i] : dl;

        if (r != nullptr)
        {
            l[i] = a * dl + b * ul[i];
            r[i] = a * dr + b * ur[i];
        }
        else
        {
            l[i] = a * dl + b * 0.5f * (ul[i] + ur[i]);
        }
    }

    for (auto c = uscite; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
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

    preset.imposta (id::dimensione, p.dimensione);
    preset.imposta (id::smorzamento, p.smorzamento);
    preset.imposta (id::larghezza, p.larghezza);
    preset.imposta (id::preRitardo, p.preRitardo);
    preset.imposta (id::tagliaBassi, p.tagliaBassi);
    preset.imposta (id::tagliaAlti, p.tagliaAlti);
    preset.imposta (id::mix, p.mix);
    preset.impostaNome (p.nome);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
