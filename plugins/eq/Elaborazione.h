#pragma once

#include "Parametri.h"
#include "../comune/Preset.h"

// Essenza EQ: sei bande, mono o stereo a seconda di dove viene messo, guadagno in ingresso e in uscita.
class Elaborazione : public juce::AudioProcessor
{
public:
    Elaborazione();

    void prepareToPlay (double frequenza, int blocco) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return "Essenza EQ"; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }

    // I preset di fabbrica sono anche i "programmi" del plugin, così li vede qualsiasi host.
    int getNumPrograms() override;
    int getCurrentProgram() override                    { return programma; }
    void setCurrentProgram (int indice) override;
    const juce::String getProgramName (int indice) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray presetFabbrica();
    void applicaFabbrica (int indice);

    float valore (const juce::String& id) const         { return parametri.getRawParameterValue (id)->load(); }

    // Come la vede l'interfaccia: la forma e i coefficienti di una banda con i parametri di adesso.
    eq::Forma forma (int banda) const;
    eq::Coefficienti coefficienti (int banda, double fc) const;
    double frequenzaCampionamento() const               { return campionamento.load(); }

    juce::AudioProcessorValueTreeState parametri;
    essenza::Preset preset { parametri, "Essenza EQ" };

private:
    struct Biquad
    {
        eq::Coefficienti c;
        double z1[2] {}, z2[2] {};

        float processa (int canale, float ingresso)
        {
            auto x = (double) ingresso;
            auto y = c.b0 * x + z1[canale];
            z1[canale] = c.b1 * x - c.a1 * y + z2[canale];
            z2[canale] = c.b2 * x - c.a2 * y;
            return (float) y;
        }
    };

    struct Impostazione
    {
        bool attiva = false; eq::Forma forma = eq::Forma::campana; float f = 0, g = 0, q = 0;
        bool operator== (const Impostazione&) const = default;
    };

    Impostazione leggiBanda (int banda) const;

    Biquad filtri[eq::numeroBande];
    Impostazione usate[eq::numeroBande];
    juce::SmoothedValue<float> guadagnoIngresso, guadagnoUscita;
    std::atomic<double> campionamento { 48000.0 };
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
