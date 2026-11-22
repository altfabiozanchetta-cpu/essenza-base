#pragma once

#include "Disegno.h"

// La finestra del plugin: preset in alto, lo spettro al centro, i due VU e i controlli in basso.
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
    void riempiPreset();
    void sceltoPreset();
    void apriSalvataggio();
    void chiudiSalvataggio (bool salva);
    void eliminaPreset();

    void manopola (juce::Slider&, const char* id, std::unique_ptr<Attacco::SliderAttachment>&);
    void menu (juce::ComboBox&, const juce::StringArray& scelte, const char* id, std::unique_ptr<Attacco::ComboBoxAttachment>&);

    Elaborazione& elab;
    StileSpettro stile;

    Spettro spettro;
    Vu vuSinistro { "L" }, vuDestro { "R" };

    juce::Slider sensibilita, decadimento, riferimento;
    juce::ComboBox modo, canali, colori, dinamica, picco;
    juce::ToggleButton gufo { "Gufo" };

    juce::ComboBox preset;
    juce::TextEditor nomeNuovo;
    juce::TextButton salva { "Salva" }, elimina { "Elimina" };
    juce::String presetMostrato;
    float confermaElimina = 0.0f;

    // Etichette disegnate in paint, sopra o sotto ogni controllo.
    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;

    std::unique_ptr<Attacco::SliderAttachment> aSensibilita, aDecadimento, aRiferimento;
    std::unique_ptr<Attacco::ComboBoxAttachment> aModo, aCanali, aColori, aDinamica, aPicco;
    std::unique_ptr<Attacco::ButtonAttachment> aGufo;

    double ultimo = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
