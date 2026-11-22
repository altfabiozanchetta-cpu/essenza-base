#pragma once

#include "Elaborazione.h"
#include "../comune/Stile.h"

// Un terminale: in alto i filtri di cattura, al centro le righe che scorrono (le più nuove in basso, la rotella torna indietro),
// a destra i contatori per tipo, in fondo la riga di comando con il cursore che lampeggia.
class Vista : public juce::AudioProcessorEditor,
              private juce::Timer
{
public:
    explicit Vista (Elaborazione&);
    ~Vista() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    using Attacco = juce::AudioProcessorValueTreeState;
    void timerCallback() override;
    void disegnaTerminale (juce::Graphics&, juce::Rectangle<int>);
    void disegnaContatori (juce::Graphics&, juce::Rectangle<int>);
    void menuSalva();

    // Un filtro acceso o spento, disegnato come un'etichetta da terminale.
    struct Interruttore : juce::ToggleButton
    {
        Interruttore (juce::String testo, juce::Colour c) : juce::ToggleButton (testo), colore (c) {}
        void paintButton (juce::Graphics&, bool sopra, bool premuto) override;
        juce::Colour colore;
    };

    struct Filtro
    {
        const char* id;
        std::unique_ptr<Interruttore> pulsante;
        std::unique_ptr<Attacco::ButtonAttachment> attacco;
    };

    struct Numero
    {
        const char* id;
        juce::String nome;
        juce::Slider slider;
        std::unique_ptr<Attacco::SliderAttachment> attacco;
    };

    Elaborazione& elab;
    essenza::Stile stile;
    juce::Font mono;
    juce::Image gufo;

    std::vector<Filtro> filtri;
    juce::ComboBox canale;
    std::unique_ptr<Attacco::ComboBoxAttachment> attaccoCanale;
    Numero numeri[3];
    Interruttore pausa { "PAUSA", essenza::colori::rosso };
    std::unique_ptr<Attacco::ButtonAttachment> attaccoPausa;
    juce::TextButton cancella { "Cancella" }, salva { "Salva" };

    juce::Rectangle<int> areaFiltri, areaTerminale, areaContatori, areaStato;
    juce::Array<std::pair<juce::Rectangle<int>, juce::String>> etichette;

    juce::int64 ultimoTotale = -1;
    int indietro = 0;             // righe scorse con la rotella; 0 = segue le nuove
    bool cursoreAcceso = true;
    int battiti = 0;
    juce::String avviso;          // l'ultimo file salvato
    double finoA = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vista)
};
