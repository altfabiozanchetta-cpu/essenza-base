#include "Elaborazione.h"
#include "Vista.h"

using namespace eq;

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;

        auto testoDb = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return decibel (v, 1, true); })
                                                      .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoHz = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return hertz (v); })
                                                      .withValueFromStringFunction (leggiCome (Unita::hertz));
        auto testoQ  = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return numero (v, 2); })
                                                      .withValueFromStringFunction (leggiCome (Unita::nessuna));

        // Frequenza e Q su scala logaritmica: la manopola si muove per ottave.
        auto logaritmica = [] (float minimo, float massimo)
        {
            return NormalisableRange<float> (minimo, massimo,
                [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
        };

        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::ingresso, 1 }, "Ingresso",
                                                      NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, testoDb));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::uscita, 1 }, "Uscita",
                                                      NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, testoDb));

        for (int b = 0; b < numeroBande; ++b)
        {
            auto n = " " + String (b + 1);
            p.add (std::make_unique<AudioParameterBool> (ParameterID { id::attiva (b), 1 }, "Banda" + n, true));
            if (b == 0 || b == numeroBande - 1)
                p.add (std::make_unique<AudioParameterChoice> (ParameterID { id::forma (b), 1 }, "Forma" + n, sceltaForma(), 1));
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::frequenza (b), 1 }, "Frequenza" + n,
                                                          logaritmica (20.0f, 20000.0f), frequenzaIniziale[b], testoHz));
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::guadagno (b), 1 }, "Guadagno" + n,
                                                          NormalisableRange<float> (-guadagnoMassimo, guadagnoMassimo, 0.1f), 0.0f, testoDb));
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::q (b), 1 }, "Q" + n,
                                                          logaritmica (0.3f, 10.0f), qIniziale, testoQ));
        }
        return p;
    }

    struct Banda { int forma; float f, g, q; };   // forma: 0 taglio, 1 scaffale, 2 campana (conta solo per la 1 e la 6)

    struct PresetFabbrica
    {
        const char* nome;
        float ingresso, uscita;
        Banda bande[numeroBande];
    };

    const PresetFabbrica fabbrica[] =
    {
        { "Neutro", 0, 0, { { 1, 40, 0, 0.71f }, { 2, 120, 0, 0.71f }, { 2, 400, 0, 0.71f }, { 2, 1500, 0, 0.71f }, { 2, 5000, 0, 0.71f }, { 1, 12000, 0, 0.71f } } },
        { "Voce",   0, 0, { { 0, 80, 0, 0.71f }, { 2, 250, -2.5f, 1.0f }, { 2, 800, 0, 1.0f }, { 2, 3000, 2.5f, 1.0f }, { 2, 6500, -1.5f, 3.0f }, { 1, 12000, 2.5f, 0.71f } } },
        { "Basso",  0, 0, { { 0, 35, 0, 0.71f }, { 2, 80, 2.0f, 0.9f }, { 2, 250, -2.5f, 1.2f }, { 2, 800, 1.5f, 1.5f }, { 2, 2500, 1.5f, 1.2f }, { 0, 9000, 0, 0.71f } } },
        { "Batteria", 0, 0, { { 0, 30, 0, 0.71f }, { 2, 60, 2.5f, 1.2f }, { 2, 400, -3.0f, 1.4f }, { 2, 2500, 1.0f, 1.0f }, { 2, 5000, 2.0f, 0.9f }, { 1, 10000, 3.0f, 0.71f } } },
        { "Togli il fango", 0, 0, { { 0, 40, 0, 0.71f }, { 2, 120, 0, 0.71f }, { 2, 300, -4.0f, 1.2f }, { 2, 1500, 0, 0.71f }, { 2, 5000, 0, 0.71f }, { 1, 12000, 0, 0.71f } } },
        { "Aria",   0, 0, { { 1, 40, 0, 0.71f }, { 2, 120, 0, 0.71f }, { 2, 400, 0, 0.71f }, { 2, 1500, 0, 0.71f }, { 2, 5000, 0, 0.71f }, { 1, 12000, 4.0f, 0.71f } } },
        { "Telefono", 0, 0, { { 0, 400, 0, 0.8f }, { 2, 120, 0, 0.71f }, { 2, 400, 0, 0.71f }, { 2, 1500, 4.0f, 1.0f }, { 2, 5000, 0, 0.71f }, { 0, 3200, 0, 0.8f } } },
    };
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withInput  ("Ingresso", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "EQ", creaParametri())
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

Forma Elaborazione::forma (int banda) const
{
    auto scelta = (banda == 0 || banda == numeroBande - 1) ? (int) valore (id::forma (banda)) : 2;
    return eq::forma (banda, scelta);
}

Elaborazione::Impostazione Elaborazione::leggiBanda (int b) const
{
    return { valore (id::attiva (b)) > 0.5f, forma (b), valore (id::frequenza (b)), valore (id::guadagno (b)), valore (id::q (b)) };
}

Coefficienti Elaborazione::coefficienti (int b, double fc) const
{
    auto i = leggiBanda (b);
    return i.attiva ? Coefficienti::calcola (i.forma, i.f, i.g, i.q, fc) : Coefficienti {};
}

void Elaborazione::prepareToPlay (double fc, int)
{
    campionamento = fc;
    for (int b = 0; b < numeroBande; ++b)
    {
        filtri[b] = {};
        usate[b] = leggiBanda (b);
        filtri[b].c = coefficienti (b, fc);
    }

    guadagnoIngresso.reset (fc, 0.02);
    guadagnoUscita.reset (fc, 0.02);
    guadagnoIngresso.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::ingresso)));
    guadagnoUscita.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::uscita)));
}

void Elaborazione::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals senzaDenormali;

    auto n = buffer.getNumSamples();
    auto canali = juce::jmin (2, getTotalNumInputChannels());
    for (auto c = canali; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    // Si ricalcola solo la banda che è cambiata; lo stato del filtro resta, così non scatta.
    auto fc = campionamento.load();
    for (int b = 0; b < numeroBande; ++b)
    {
        auto adesso = leggiBanda (b);
        if (! (adesso == usate[b]))
        {
            usate[b] = adesso;
            filtri[b].c = adesso.attiva ? Coefficienti::calcola (adesso.forma, adesso.f, adesso.g, adesso.q, fc) : Coefficienti {};
        }
    }

    guadagnoIngresso.setTargetValue (juce::Decibels::decibelsToGain (valore (id::ingresso)));
    guadagnoUscita.setTargetValue (juce::Decibels::decibelsToGain (valore (id::uscita)));

    float* dati[2] = { buffer.getWritePointer (0), canali > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int i = 0; i < n; ++i)
    {
        auto gi = guadagnoIngresso.getNextValue();
        auto gu = guadagnoUscita.getNextValue();

        for (int c = 0; c < canali; ++c)
        {
            auto x = dati[c][i] * gi;
            for (auto& f : filtri)
                x = f.processa (c, x);
            dati[c][i] = x * gu;
        }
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

    preset.imposta (id::ingresso, p.ingresso);
    preset.imposta (id::uscita, p.uscita);

    for (int b = 0; b < numeroBande; ++b)
    {
        auto& banda = p.bande[b];
        preset.imposta (id::attiva (b), 1.0f);
        if (b == 0 || b == numeroBande - 1)
            preset.imposta (id::forma (b), (float) banda.forma);
        preset.imposta (id::frequenza (b), banda.f);
        preset.imposta (id::guadagno (b), banda.g);
        preset.imposta (id::q (b), banda.q);
    }

    preset.impostaNome (p.nome);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
