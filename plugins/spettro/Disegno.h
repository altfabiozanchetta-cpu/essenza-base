#pragma once

#include "Elaborazione.h"

// Manopole, menu e pulsanti come in Essenza.
class StileSpettro : public juce::LookAndFeel_V4
{
public:
    StileSpettro();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float inizio, float fine, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool sopra, bool premuto) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool premuto, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override             { return juce::FontOptions (13.0f); }
    juce::Font getPopupMenuFont() override                            { return juce::FontOptions (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override    { return juce::FontOptions (13.0f); }
    void drawLabel (juce::Graphics&, juce::Label&) override;
};

// Le 16 bande con la loro balistica: salita immediata, discesa a velocità costante in dB/s, picchi trattenuti.
// Un clic azzera i picchi e il massimo.
class Spettro : public juce::Component
{
public:
    explicit Spettro (Elaborazione&);

    void aggiorna (float secondi);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void disegnaGriglia (juce::Graphics&, juce::Rectangle<float> area, float dinamica, bool specchio);
    void disegnaBarre (juce::Graphics&, juce::Rectangle<float> area, bool led);
    void disegnaCurva (juce::Graphics&, juce::Rectangle<float> area);
    void disegnaSpecchio (juce::Graphics&, juce::Rectangle<float> area);

    float normale (float db) const;
    juce::Rectangle<float> areaGrafico() const;

    Elaborazione& elab;
    juce::Image gufo;
    float livello[2][spettro::numeroBande];
    float picco[2][spettro::numeroBande];
    float etaPicco[2][spettro::numeroBande] {};
    float massimo = -120.0f;
    float dinamica = 60.0f;
    int canali = 2;
    spettro::Schema schema;
    bool mostraPicco = true;
};

// Uno strumento a lancetta: scala VU vera (lineare in tensione), lancetta con massa e smorzamento,
// spia del picco quando un campione passa -1 dBFS.
class Vu : public juce::Component
{
public:
    explicit Vu (juce::String nome);

    void aggiorna (float efficaceLineare, float piccoLineare, float riferimentoDb, float secondi);
    void paint (juce::Graphics&) override;

private:
    static float posizione (float vu);

    juce::String nome;
    float lancetta = 0.0f, velocita = 0.0f, bersaglio = 0.0f;
    float spia = 0.0f;   // secondi di accensione rimasti
};
