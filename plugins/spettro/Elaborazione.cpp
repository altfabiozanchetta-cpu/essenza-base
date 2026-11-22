#include "Elaborazione.h"
#include "Vista.h"

using namespace spettro;

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout creaParametri()
    {
        using namespace juce;
        auto testoDb = [] (float v, int) { return decibel (v); };

        AudioProcessorValueTreeState::ParameterLayout p;
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::sensibilita, 1 }, "Sensibilità"_u,
                                                      NormalisableRange<float> (-24.0f, 24.0f, 0.5f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (testoDb)));
        p.add (std::make_unique<AudioParameterChoice> (ParameterID { id::dinamica, 1 }, "Dinamica", sceltaDinamica(), 2));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::decadimento, 1 }, "Decadimento",
                                                      NormalisableRange<float> (3.0f, 90.0f, 0.5f, 0.5f), 24.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (
                                                          [] (float v, int) { return String (v, 0) + " dB/s"; })));
        p.add (std::make_unique<AudioParameterChoice> (ParameterID { id::picco, 1 }, "Tenuta picco", sceltaPicco(), 3));
        p.add (std::make_unique<AudioParameterChoice> (ParameterID { id::canali, 1 }, "Canali", sceltaCanali(), 1));
        p.add (std::make_unique<AudioParameterChoice> (ParameterID { id::modo, 1 }, "Modo", sceltaModo(), 0));
        p.add (std::make_unique<AudioParameterChoice> (ParameterID { id::colori, 1 }, "Colori", sceltaColori(), 0));
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id::riferimento, 1 }, "Riferimento VU",
                                                      NormalisableRange<float> (-24.0f, -6.0f, 0.5f), -18.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (
                                                          [] (float v, int) { return String (v, 1).replaceCharacter ('.', ',') + " dBFS"; })));
        p.add (std::make_unique<AudioParameterBool> (ParameterID { id::gufo, 1 }, "Gufo", true));
        return p;
    }

    // Il massimo dall'ultima lettura, senza blocchi.
    void alza (std::atomic<float>& a, float v)
    {
        auto attuale = a.load (std::memory_order_relaxed);
        while (v > attuale && ! a.compare_exchange_weak (attuale, v, std::memory_order_relaxed)) {}
    }

    struct PresetFabbrica
    {
        const char* nome;
        float sensibilita; int dinamica; float decadimento; int picco; int canali; int modo; int colori; float riferimento; bool gufo;
    };

    const PresetFabbrica fabbrica[] =
    {
        { "Essenza",          0.0f, 2, 24.0f, 3, 1, 0, 0, -18.0f, true  },
        { "LED classico",     0.0f, 1, 30.0f, 3, 1, 1, 3, -18.0f, true  },
        { "Curva morbida",    0.0f, 2, 10.0f, 0, 1, 2, 2, -18.0f, true  },
        { "Specchio stereo",  0.0f, 2, 20.0f, 2, 1, 3, 1, -18.0f, true  },
        { "Mastering",        6.0f, 0,  8.0f, 5, 0, 0, 4, -14.0f, false },
    };
}

//==============================================================================
void Elaborazione::Biquad::passaBanda (double f, double fc, double q)
{
    f = juce::jmin (f, fc * 0.45);   // mai oltre Nyquist
    auto w = juce::MathConstants<double>::twoPi * f / fc;
    auto alfa = std::sin (w) / (2.0 * q);
    auto a0 = 1.0 + alfa;

    b0 = (float) (alfa / a0);
    b1 = 0.0f;
    b2 = (float) (-alfa / a0);
    a1 = (float) (-2.0 * std::cos (w) / a0);
    a2 = (float) ((1.0 - alfa) / a0);
    azzera();
}

//==============================================================================
Elaborazione::Elaborazione()
    : AudioProcessor (BusesProperties().withInput  ("Ingresso", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Uscita",   juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "Spettro", creaParametri())
{
    parametri.state.setProperty ("preset", fabbrica[0].nome, nullptr);
}

bool Elaborazione::isBusesLayoutSupported (const BusesLayout& layout) const
{
    auto uscita = layout.getMainOutputChannelSet();
    if (uscita != juce::AudioChannelSet::mono() && uscita != juce::AudioChannelSet::stereo())
        return false;
    return layout.getMainInputChannelSet() == uscita;
}

void Elaborazione::prepareToPlay (double fc, int)
{
    for (int b = 0; b < numeroBande; ++b)
    {
        for (int c = 0; c < 2; ++c)
        {
            filtri[c][b][0].passaBanda (frequenze[b], fc, 1.5);
            filtri[c][b][1].passaBanda (frequenze[b], fc, 1.5);
            inviluppo[c][b] = 0.0f;
        }

        // Le bande basse hanno bisogno di qualche periodo per dire quanto suonano.
        auto tau = juce::jmax (0.012, 1.5 / frequenze[b]);
        coeffBanda[b] = (float) (1.0 - std::exp (-1.0 / (tau * fc)));
    }

    coeffVu = (float) (1.0 - std::exp (-1.0 / (0.05 * fc)));
    inviluppoVu[0] = inviluppoVu[1] = 0.0f;
}

void Elaborazione::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals senzaDenormali;

    auto n = buffer.getNumSamples();
    auto ingressi = getTotalNumInputChannels();

    for (auto c = ingressi; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    if (ingressi == 0 || n == 0)
        return;

    const float* canale[2] = { buffer.getReadPointer (0), buffer.getReadPointer (ingressi > 1 ? 1 : 0) };

    // VU e picco del campione: sempre sinistro e destro.
    for (int c = 0; c < 2; ++c)
    {
        auto* x = canale[c];
        auto inv = inviluppoVu[c];
        float massimo = 0.0f, picco = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            picco = juce::jmax (picco, std::abs (x[i]));
            inv += coeffVu * (x[i] * x[i] - inv);
            massimo = juce::jmax (massimo, inv);
        }

        inviluppoVu[c] = inv;
        alza (efficace[c], std::sqrt (massimo));
        alza (piccoCampione[c], picco);
    }

    // Le bande: in mono la somma dei due canali va nel primo.
    auto mono = valore (id::canali) < 0.5f;

    for (int c = 0; c < (mono ? 1 : 2); ++c)
    {
        for (int b = 0; b < numeroBande; ++b)
        {
            auto& f1 = filtri[c][b][0];
            auto& f2 = filtri[c][b][1];
            auto k = coeffBanda[b];
            auto inv = inviluppo[c][b];
            float massimo = 0.0f;

            for (int i = 0; i < n; ++i)
            {
                auto x = mono ? 0.5f * (canale[0][i] + canale[1][i]) : canale[c][i];
                auto y = f2.processa (f1.processa (x));
                inv += k * (y * y - inv);
                massimo = juce::jmax (massimo, inv);
            }

            inviluppo[c][b] = inv;
            alza (bande[c][b], std::sqrt (massimo));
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

juce::File Elaborazione::cartellaPreset()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Essenza").getChildFile ("Preset").getChildFile ("Essenza Spettro");
}

juce::StringArray Elaborazione::presetUtente() const
{
    juce::StringArray nomi;
    for (auto& f : cartellaPreset().findChildFiles (juce::File::findFiles, false, "*.xml"))
        nomi.add (f.getFileNameWithoutExtension());
    nomi.sortNatural();
    return nomi;
}

void Elaborazione::impostaParametro (const char* id, float valoreReale)
{
    if (auto* p = parametri.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (valoreReale));
}

void Elaborazione::impostaNome (const juce::String& nome)
{
    parametri.state.setProperty ("preset", nome, nullptr);
}

juce::String Elaborazione::nomePreset() const
{
    return parametri.state.getProperty ("preset").toString();
}

void Elaborazione::applicaFabbrica (int indice)
{
    auto& p = fabbrica[juce::jlimit (0, getNumPrograms() - 1, indice)];
    programma = indice;

    impostaParametro (id::sensibilita, p.sensibilita);
    impostaParametro (id::dinamica,    (float) p.dinamica);
    impostaParametro (id::decadimento, p.decadimento);
    impostaParametro (id::picco,       (float) p.picco);
    impostaParametro (id::canali,      (float) p.canali);
    impostaParametro (id::modo,        (float) p.modo);
    impostaParametro (id::colori,      (float) p.colori);
    impostaParametro (id::riferimento, p.riferimento);
    impostaParametro (id::gufo,        p.gufo ? 1.0f : 0.0f);
    impostaNome (p.nome);
}

bool Elaborazione::caricaUtente (const juce::String& nome)
{
    auto xml = juce::XmlDocument::parse (cartellaPreset().getChildFile (nome + ".xml"));
    if (xml == nullptr)
        return false;

    // Parametro per parametro e avvisando l'host, che così sa del cambio.
    auto stato = juce::ValueTree::fromXml (*xml);
    for (auto figlio : stato)
        if (figlio.hasProperty ("id") && figlio.hasProperty ("value"))
            if (auto* p = parametri.getParameter (figlio["id"].toString()))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) figlio["value"]));

    impostaNome (nome);
    return true;
}

bool Elaborazione::salvaUtente (const juce::String& nome)
{
    auto pulito = juce::File::createLegalFileName (nome.trim());
    if (pulito.isEmpty())
        return false;

    auto cartella = cartellaPreset();
    if (! cartella.createDirectory())
        return false;

    impostaNome (pulito);
    auto xml = parametri.copyState().createXml();
    return xml != nullptr && xml->writeTo (cartella.getChildFile (pulito + ".xml"));
}

bool Elaborazione::eliminaUtente (const juce::String& nome)
{
    return cartellaPreset().getChildFile (nome + ".xml").deleteFile();
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Elaborazione();
}
