#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

// Il disegno della coda: il silenzio del pre-ritardo, poi la discesa fino a -60 dB. Il colore segue il taglio degli alti,
// lo spessore delle due metà la larghezza stereo.
class Coda : public juce::Component
{
public:
    explicit Coda (Elaborazione&);
    void paint (juce::Graphics&) override;

private:
    Elaborazione& elab;
    juce::Image gufo;
};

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

    Elaborazione& elab;
    essenza::Stile stile;
    Coda coda;
    essenza::BarraPreset barra;
    Manopola manopole[7];

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;
    float firma = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
