#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

namespace campionatore
{
    // La forma d'onda della parte caricata: i bordi di inizio e fine si trascinano, un clic altrove suona la nota di
    // riferimento finché il mouse resta giù. La linea chiara è dove sta suonando la voce più recente.
    class Onda : public juce::Component
    {
    public:
        explicit Onda (Elaborazione& e) : elab (e) {}

        void aggiorna();
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        float xDi (float frazione) const;
        float frazioneDi (float x) const;
        const char* bordoVicino (float x) const;   // id::inizio, id::fine o nullptr

        Elaborazione& elab;
        const char* trascinato = nullptr;
        bool suona = false;
        float testina = -1.0f;
        const void* disegnato = nullptr;
    };
}

// In alto file e forma d'onda, sotto le manopole: nota, accordatura, ADSR, velocità, volume; poi Loop e Intero.
// Si carica con «Apri», trascinando un file sulla finestra, o da Essenza (clic destro sulla clip).
class Vista : public juce::AudioProcessorEditor,
              public juce::FileDragAndDropTarget,
              private juce::Timer
{
public:
    explicit Vista (Elaborazione&);
    ~Vista() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override   { sopra = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override              { sopra = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    using Attacco = juce::AudioProcessorValueTreeState;
    void timerCallback() override;
    void apri();

    struct Manopola
    {
        juce::String id, nome;
        juce::Slider slider;
        std::unique_ptr<Attacco::SliderAttachment> attacco;
    };

    Elaborazione& elab;
    essenza::Stile stile;
    essenza::BarraPreset barra;
    campionatore::Onda onda;
    juce::TextButton apriPulsante { "Apri..." }, togliPulsante { "Togli" };
    juce::ToggleButton loop { "Loop" }, intero { "Intero" };
    std::unique_ptr<Attacco::ButtonAttachment> attaccoLoop, attaccoIntero;
    juce::OwnedArray<Manopola> manopole;
    std::unique_ptr<juce::FileChooser> scelta;
    juce::Image gufo;
    juce::Rectangle<int> areaNome, areaGufo, areaPicco;
    juce::String nomeMostrato;
    float picco = 0.0f;
    bool sopra = false;

    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
