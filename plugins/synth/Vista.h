#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

namespace synth
{
    // L'onda che esce, ferma su un passaggio per lo zero in salita, con il gufo dietro e quante voci suonano.
    class Oscilloscopio : public juce::Component
    {
    public:
        Oscilloscopio (Elaborazione&, juce::Image gufo);
        void aggiorna();
        void paint (juce::Graphics&) override;

    private:
        Elaborazione& elab;
        juce::Image gufo;
        float campioni[Elaborazione::lunghezzaTraccia] {};
        float picco = 0.0f;
        int voci = 0;
    };
}

// Sei sezioni in tre file: oscillatori e filtro; i due inviluppi e l'oscilloscopio; LFO e voci.
class Vista : public juce::AudioProcessorEditor,
              private juce::Timer
{
public:
    explicit Vista (Elaborazione&);
    ~Vista() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Attacco = juce::AudioProcessorValueTreeState;
    void timerCallback() override;

    struct Manopola
    {
        const char* id;
        const char* nome;
        juce::Slider slider;
        std::unique_ptr<Attacco::SliderAttachment> attacco;
    };

    struct Menu
    {
        Menu (const char* i, const char* n) : id (i), nome (n) {}
        const char* id;
        const char* nome;   // la scritta piccola davanti, anche vuota
        juce::ComboBox scelta;
        std::unique_ptr<Attacco::ComboBoxAttachment> attacco;
    };

    struct Sezione
    {
        const char* titolo;
        int primaManopola, manopole;   // indici in manopole[]
        int primoMenu, menu;           // indici in menu[]
        juce::Rectangle<int> area;
    };

    Elaborazione& elab;
    essenza::Stile stile;
    essenza::BarraPreset barra;
    synth::Oscilloscopio oscilloscopio;
    Manopola manopole[33];
    Menu menu[6];
    Sezione sezioni[6];

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
