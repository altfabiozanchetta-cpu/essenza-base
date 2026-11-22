#pragma once

#include <JuceHeader.h>

namespace te = tracktion;

class Sessione;
class ServerMcp;
class ScansionePlugin;
class Registro;
struct ContestoUi;
class VistaTracce;
class PannelloMixer;
class PannelloNote;
class PannelloPlugin;
class PannelloTastiera;
class FinestraTracce;

// Palette zen: fondo quasi nero, testo grigio caldo, un solo accento (l'ambra del Gufo).
namespace colori
{
    const juce::Colour fondo     { 0xff111214 };
    const juce::Colour superficie{ 0xff1a1b1e };
    const juce::Colour linea     { 0xff26272b };
    const juce::Colour testo     { 0xffc9c3b8 };
    const juce::Colour chiaro    { 0xfff0ebe0 };
    const juce::Colour secondario{ 0xff9a948a };
    const juce::Colour accento   { 0xffe0a83a };
}

class StileZen : public juce::LookAndFeel_V4
{
public:
    StileZen();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool sopra, bool premuto) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool sopra, bool premuto) override;
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int, int) override {}
    int getTabButtonBestWidth (juce::TabBarButton&, int) override    { return 104; }
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
};

// La finestra principale: trasporto in alto, tracce al centro, pannello a schede in basso.
class Finestra : public juce::Component,
                 private juce::ChangeListener,
                 private juce::Timer
{
public:
    Finestra (te::Engine&, Sessione&, ServerMcp&, ScansionePlugin&, Registro&);
    ~Finestra() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // Prima di lasciare il progetto: true se si può andare avanti. Chiede solo se c'è qualcosa da perdere.
    bool confermaUscitaDalProgetto();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void scegliAsioAlPrimoAvvio();
    void accendiCanaliAudio();
    void apriImpostazioniAudio();
    void apriProgetto();
    void salvaConNome();
    void importaAudio();
    void esportaMix();
    void menuPreroll();
    void menuClock();
    void apriTracce();
    void aggiornaTesti();

    te::Engine& engine;
    Sessione& sessione;
    ServerMcp& mcp;
    ScansionePlugin& scansione;
    juce::AudioDeviceManager& dispositivi;

    std::unique_ptr<ContestoUi> contesto;
    std::unique_ptr<VistaTracce> vista;
    std::unique_ptr<PannelloMixer> mixer;
    std::unique_ptr<PannelloNote> pannelloNote;
    std::unique_ptr<PannelloPlugin> pannelloPlugin;
    std::unique_ptr<PannelloTastiera> pannelloTastiera;
    std::unique_ptr<FinestraTracce> finestraTracce;

    juce::TabbedComponent schede { juce::TabbedButtonBar::TabsAtTop };

    juce::TextButton riavvolgi { "|<" }, play { ">" }, stop { "[]" }, registra { "Rec" }, loop { "Loop" }, base { "Base" }, click { "Click" }, preroll { "Pre" }, midiClock { "Sync" };
    juce::TextButton nuovo { "Nuovo" }, apri { "Apri" }, salva { "Salva" }, salvaCome { "Salva con nome" }, importa { "Importa" }, esporta { "Esporta" }, audio { "Audio" }, aggiungi { "+ Traccia" };
    juce::Label bpm, metro;

    juce::String posizione, progetto, statoSinistra, statoDestra, avviso;
    std::unique_ptr<juce::FileChooser> scelta;
    int conteggioTimer = 0;
    int xPosizione = 0;   // dove si disegna il tempo, a destra dei pulsanti del trasporto

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Finestra)
};
