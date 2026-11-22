#pragma once

#include "Essenza.h"

namespace essenza
{
    // Manopole, menu e pulsanti come in Essenza.
    class Stile : public juce::LookAndFeel_V4
    {
    public:
        Stile();

        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float inizio, float fine, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool sopra, bool premuto) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool premuto, int, int, int, int, juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override             { return juce::FontOptions (13.0f); }
        juce::Font getPopupMenuFont() override                            { return juce::FontOptions (13.0f); }
        juce::Font getTextButtonFont (juce::TextButton&, int) override    { return juce::FontOptions (13.0f); }
        void drawLabel (juce::Graphics&, juce::Label&) override;
    };

    // Una manopola rotante con il valore sotto, collegabile a un parametro.
    inline void preparaManopola (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 80, 15);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    }
}
