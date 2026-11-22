#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

// La curva di trasferimento: entrata in orizzontale, uscita in verticale, da -60 a 0 dB; il punto è il picco di adesso.
class Trasferimento : public juce::Component
{
public:
    explicit Trasferimento (Elaborazione&);
    void paint (juce::Graphics&) override;
    void mostraLivello (float db)   { livello = db; repaint(); }

private:
    Elaborazione& elab;
    float livello = -100.0f;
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
    Trasferimento trasferimento;
    essenza::Storia storia;
    essenza::BarraPreset barra;
    Manopola manopole[7];

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;
    float picco = -100.0f, riduzione = 0.0f;   // con la discesa lenta, per gli occhi

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
