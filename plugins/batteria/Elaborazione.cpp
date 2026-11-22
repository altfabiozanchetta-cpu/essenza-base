#include "Elaborazione.h"
#include "Vista.h"

using namespace batteria;
using namespace essenza;

namespace
{
    struct Valore { juce::String id; float v; };
    struct PresetFabbrica { const char* nome; std::vector<Valore> valori; };   // ciò che non c'è resta al predefinito

    // Per comodità: tre valori di un pezzo (livello dB, accordatura st, lunghezza).
    std::vector<Valore> pezzo (int p, float livello, float accordatura, float lunghezza)
    {
        return { { id::livello (p), livello }, { id::accordatura (p), accordatura }, { id::lunghezza (p), lunghezza } };
    }

    std::vector<Valore> unisci (std::initializer_list<std::vector<Valore>> parti)
    {
        std::vector<Valore> tutti;
        for (auto& p : parti) tutti.insert (tutti.end(), p.begin(), p.end());
        return tutti;
    }

    const PresetFabbrica fabbrica[] =
    {
        { "Analogica", {} },
        { "Corta",     unisci ({ pezzo (cassa, 0, 1, 0.5f), pezzo (rullante, 0, 1, 0.6f), pezzo (chiuso, -2, 0, 0.6f),
                                 pezzo (aperto, -2, 0, 0.5f), pezzo (piatto, -3, 0, 0.5f) }) },
        { "Profonda",  unisci ({ pezzo (cassa, 1, -3, 1.8f), pezzo (rullante, 0, -2, 1.3f), pezzo (tomBasso, 0, -3, 1.4f),
                                 pezzo (tomAlto, 0, -2, 1.3f), pezzo (piatto, -2, -2, 1.4f) }) },
        { "Leggera",   unisci ({ pezzo (cassa, -4, 0, 0.8f), pezzo (rullante, -6, 0, 0.8f), pezzo (battimani, -6, 0, 1),
                                 pezzo (chiuso, -6, 0, 0.8f), pezzo (aperto, -8, 0, 0.8f), pezzo (piatto, -10, 0, 1) }) },
        { "Grintosa",  unisci ({ { { id::grinta, 0.6f } }, pezzo (cassa, 1, 0, 1.1f), pezzo (rullante, 1, 1, 1.0f) }) },
    };

    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout p;

        auto testoDb = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= -29.95f ? String ("spento") : decibel (v, 1, true); })
                                                      .withValueFromStringFunction ([] (const String& t) { return t.trim().equalsIgnoreCase ("spento") ? -30.0f : daTesto (t, Unita::nessuna); });
        auto testoSt = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.04f ? "+" : "") + numero (v, 1) + " st"; })
                                                      .withValueFromStringFunction (leggiCome (Unita::nessuna));
        auto testoPc = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
                                                      .withValueFromStringFunction (leggiCome (Unita::percento));
        NormalisableRange<float> lunghezze (0.25f, 4.0f,
                                            [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                                            [] (float a, float b, float y) { return std::log (y / a) / std::log (b / a); });

        for (int i = 0; i < pezzi; ++i)
        {
            auto nome = String::fromUTF8 (descrizioni[i].breve);
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::livello (i), 1 }, nome + " livello",
                                                          NormalisableRange<float> (-30.0f, 6.0f, 0.1f), 0.0f, testoDb));
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::accordatura (i), 1 }, nome + " accordatura",
                                                          NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, testoSt));
            p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::lunghezza (i), 1 }, nome + " lunghezza", lunghezze, 1.0f, testoPc));
        }
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::grinta, 1 }, "Grinta", NormalisableRange<float> (0.0f, 1.0f), 0.0f, testoPc));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::volume, 1 }, "Volume", NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return decibel (v, 1, true); })
                                                                                     .withValueFromStringFunction (leggiCome (Unita::nessuna))));
        return p;
    }
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withOutput ("Uscita", juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "Batteria", creaParametri())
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
    miscela.setSize (2, juce::jmax (1, blocco));
    for (int i = 0; i < pezzi; ++i)
        tamburi[i].prepara (i, fc);
    guadagno.reset (fc, 0.02);
    guadagno.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (valore (id::volume)));
}

void Elaborazione::colpisci (int p, float velocita)
{
    if (p == chiuso)
        tamburi[aperto].soffoca();

    auto livello = valore (id::livello (p));
    if (livello <= -29.95f)
        return;   // spento

    tamburi[p].colpisci (velocita, juce::Decibels::decibelsToGain (livello), valore (id::accordatura (p)), valore (id::lunghezza (p)));
    alza (colpi[p], juce::jmax (0.01f, velocita));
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

    auto* l = miscela.getWritePointer (0);
    auto* r = miscela.getWritePointer (1);
    auto rendi = [&] (int da, int a)
    {
        for (auto& t : tamburi)
            t.elabora (l + da, r + da, a - da);
    };

    // I pad cliccati suonano all'inizio del blocco.
    for (int i = 0; i < pezzi; ++i)
        if (auto v = richieste[i].exchange (0.0f); v > 0.0f)
            colpisci (i, v);

    int posizione = 0;
    for (const auto meta : midi)
    {
        auto m = meta.getMessage();
        if (! m.isNoteOn())
            continue;
        auto p = pezzoDellaNota (m.getNoteNumber());
        if (p < 0)
            continue;
        auto quando = juce::jlimit (0, n, meta.samplePosition);
        if (quando > posizione)
            rendi (posizione, quando);
        posizione = juce::jmax (posizione, quando);
        colpisci (p, m.getFloatVelocity());
    }
    if (posizione < n)
        rendi (posizione, n);

    // Grinta: da 0 (niente) si passa con continuità alla tangente iperbolica, a parità di picco a fondo scala.
    auto grinta = valore (id::grinta);
    auto spinta = 1.0f + 4.0f * grinta, norma = 1.0f / std::tanh (spinta);
    guadagno.setTargetValue (juce::Decibels::decibelsToGain (valore (id::volume)));

    auto canali = buffer.getNumChannels();
    float picco = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        auto sl = l[i], sr = r[i];
        if (grinta > 0.0f)
        {
            sl += grinta * (std::tanh (sl * spinta) * norma - sl);
            sr += grinta * (std::tanh (sr * spinta) * norma - sr);
        }
        auto g = guadagno.getNextValue();
        sl *= g;
        sr *= g;
        if (canali >= 2)
        {
            buffer.setSample (0, i, sl);
            buffer.setSample (1, i, sr);
        }
        else if (canali == 1)
            buffer.setSample (0, i, 0.5f * (sl + sr));
        picco = juce::jmax (picco, std::abs (sl), std::abs (sr));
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
