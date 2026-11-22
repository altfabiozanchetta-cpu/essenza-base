#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

// La risposta dell'equalizzatore con i sei punti delle bande. Un punto si trascina (frequenza e guadagno),
// la rotella cambia il Q, il doppio clic rimette il guadagno a zero.
class Curva : public juce::Component
{
public:
    explicit Curva (Elaborazione&);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int selezionata = -1;
    std::function<void()> onSelezione;

private:
    juce::Rectangle<float> areaGrafico() const;
    float xDaFrequenza (double f) const;
    double frequenzaDaX (float x) const;
    float yDaDecibel (double db) const;
    double decibelDaY (float y) const;
    juce::Point<float> punto (int banda) const;
    int bandaVicina (juce::Point<float>) const;
    void imposta (const juce::String& id, float valoreReale);
    void seleziona (int banda);

    Elaborazione& elab;
    juce::Image gufo;
    int sopra = -1, trascinata = -1;
};

// La finestra: titolo e preset in alto, la curva, poi una colonna per banda e ingresso e uscita a destra.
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
    void manopola (juce::Slider&, const juce::String& id, std::unique_ptr<Attacco::SliderAttachment>&, double perDoppioClic);

    struct ColonnaBanda
    {
        juce::TextButton attiva;
        juce::ComboBox forma;   // solo la prima e l'ultima
        juce::Slider frequenza, guadagno, q;
        std::unique_ptr<Attacco::ButtonAttachment> aAttiva;
        std::unique_ptr<Attacco::ComboBoxAttachment> aForma;
        std::unique_ptr<Attacco::SliderAttachment> aFrequenza, aGuadagno, aQ;
    };

    Elaborazione& elab;
    essenza::Stile stile;
    Curva curva;
    essenza::BarraPreset barra;

    ColonnaBanda colonne[eq::numeroBande];
    juce::Slider ingresso, uscita;
    std::unique_ptr<Attacco::SliderAttachment> aIngresso, aUscita;

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;
    juce::Rectangle<int> areaColonne[eq::numeroBande];
    float firma = 0.0f;   // somma dei parametri: se cambia, si ridisegna la curva

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
