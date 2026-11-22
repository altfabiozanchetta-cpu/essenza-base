#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

// La storia della riduzione, tre manopole e le letture: picco in uscita e riduzione massima (un clic le azzera).
class Vista : public juce::AudioProcessorEditor,
              private juce::Timer
{
public:
    explicit Vista (Elaborazione&);
    ~Vista() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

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
    essenza::Storia storia;
    essenza::BarraPreset barra;
    Manopola manopole[3];

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;
    juce::Rectangle<int> areaLetture;
    float massimoUscita = 0.0f, massimaRiduzione = 0.0f;   // dall'ultimo azzeramento

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
