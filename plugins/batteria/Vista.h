#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

namespace batteria
{
    // Un pad: nome e nota, si accende a ogni colpo; un clic lo suona (più in alto, più forte).
    class Pad : public juce::Component
    {
    public:
        Pad (Elaborazione& e, int p) : elab (e), pezzo (p) {}

        void aggiorna();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        Elaborazione& elab;
        int pezzo;
        float luce = 0.0f;
    };
}

// Una colonna per pezzo (pad, livello, accordatura, lunghezza) e una per l'uscita (grinta, volume) con il gufo.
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
        juce::String id, nome;
        juce::Slider slider;
        std::unique_ptr<Attacco::SliderAttachment> attacco;
    };

    Elaborazione& elab;
    essenza::Stile stile;
    essenza::BarraPreset barra;
    juce::OwnedArray<batteria::Pad> pad;
    juce::OwnedArray<Manopola> manopole;   // tre per pezzo, poi grinta e volume
    juce::Image gufo;
    juce::Rectangle<int> areaGufo, areaPicco;
    float picco = 0.0f;

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
