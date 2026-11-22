#include "Stile.h"

namespace essenza
{
    Stile::Stile()
    {
        setColour (juce::ResizableWindow::backgroundColourId, colori::fondo);
        setColour (juce::TextButton::buttonColourId, colori::superficie);
        setColour (juce::TextButton::buttonOnColourId, colori::accento);
        setColour (juce::TextButton::textColourOffId, colori::testo);
        setColour (juce::TextButton::textColourOnId, colori::fondo);
        setColour (juce::Label::textColourId, colori::testo);
        setColour (juce::ComboBox::backgroundColourId, colori::superficie);
        setColour (juce::ComboBox::textColourId, colori::testo);
        setColour (juce::ComboBox::outlineColourId, colori::superficie);
        setColour (juce::ComboBox::arrowColourId, colori::secondario);
        setColour (juce::PopupMenu::backgroundColourId, colori::superficie);
        setColour (juce::PopupMenu::textColourId, colori::testo);
        setColour (juce::PopupMenu::headerTextColourId, colori::secondario);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colori::accento);
        setColour (juce::PopupMenu::highlightedTextColourId, colori::fondo);
        setColour (juce::ToggleButton::textColourId, colori::testo);
        setColour (juce::ToggleButton::tickColourId, colori::accento);
        setColour (juce::ToggleButton::tickDisabledColourId, colori::secondario);
        setColour (juce::Slider::textBoxTextColourId, colori::testo);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::backgroundColourId, colori::superficie);
        setColour (juce::TextEditor::textColourId, colori::chiaro);
        setColour (juce::TextEditor::outlineColourId, colori::linea);
        setColour (juce::TextEditor::focusedOutlineColourId, colori::accento);
        setColour (juce::TextEditor::highlightColourId, colori::accento.withAlpha (0.35f));
        setColour (juce::CaretComponent::caretColourId, colori::accento);
    }

    void Stile::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float inizio, float fine, juce::Slider& s)
    {
        auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        auto raggio = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 3.0f;
        auto centro = area.getCentre();
        auto angolo = inizio + pos * (fine - inizio);
        auto spessore = raggio > 22.0f ? 3.0f : 2.5f;
        juce::PathStrokeType tratto (spessore, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path traccia;
        traccia.addCentredArc (centro.x, centro.y, raggio, raggio, 0.0f, inizio, fine, true);
        g.setColour (colori::linea.brighter (0.15f));
        g.strokePath (traccia, tratto);

        // Le manopole con lo zero in mezzo (guadagni) partono dal centro dell'arco.
        auto daMezzo = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        auto partenza = daMezzo ? inizio + (float) s.valueToProportionOfLength (0.0) * (fine - inizio) : inizio;

        juce::Path valore;
        valore.addCentredArc (centro.x, centro.y, raggio, raggio, 0.0f, juce::jmin (partenza, angolo), juce::jmax (partenza, angolo), true);
        g.setColour (s.isEnabled() ? colori::accento : colori::secondario.withAlpha (0.5f));
        g.strokePath (valore, tratto);

        auto corpo = raggio - (raggio > 22.0f ? 6.0f : 5.0f);
        g.setGradientFill (juce::ColourGradient (colori::superficie.brighter (0.25f), centro.x, centro.y - corpo,
                                                 colori::superficie.darker (0.2f), centro.x, centro.y + corpo, false));
        g.fillEllipse (juce::Rectangle<float> (corpo * 2.0f, corpo * 2.0f).withCentre (centro));

        auto punta = centro.getPointOnCircumference (corpo - 3.0f, angolo);
        auto base  = centro.getPointOnCircumference (corpo * 0.3f, angolo);
        g.setColour (s.isEnabled() ? colori::chiaro : colori::secondario);
        g.drawLine ({ base, punta }, 2.0f);
    }

    void Stile::drawLabel (juce::Graphics& g, juce::Label& l)
    {
        // Valori sotto le manopole e testo dei menu: senza cornice.
        if (l.isBeingEdited())
            return LookAndFeel_V4::drawLabel (g, l);

        auto manopola = dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr;
        g.setColour (colori::testo);
        g.setFont (manopola ? juce::Font (juce::FontOptions (12.0f)) : getLabelFont (l));
        g.drawFittedText (l.getText(), getLabelBorderSize (l).subtractedFrom (l.getLocalBounds()),
                          manopola ? juce::Justification::centred : l.getJustificationType(), 1);
    }

    void Stile::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool sopra, bool premuto)
    {
        auto colore = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : colori::superficie;
        if (premuto)     colore = colore.brighter (0.15f);
        else if (sopra)  colore = colore.brighter (0.07f);

        g.setColour (colore);
        g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (0.5f), 3.0f);
    }

    void Stile::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
    {
        auto area = juce::Rectangle<float> ((float) w, (float) h).reduced (0.5f);
        g.setColour (c.isMouseOver (true) ? colori::superficie.brighter (0.07f) : colori::superficie);
        g.fillRoundedRectangle (area, 3.0f);

        juce::Path freccia;
        auto cx = (float) w - 9.0f, cy = (float) h * 0.5f;
        freccia.startNewSubPath (cx - 3.5f, cy - 2.0f);
        freccia.lineTo (cx, cy + 2.0f);
        freccia.lineTo (cx + 3.5f, cy - 2.0f);
        g.setColour (colori::secondario);
        g.strokePath (freccia, juce::PathStrokeType (1.5f));
    }

    void Stile::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
    {
        l.setBounds (3, 1, c.getWidth() - 17, c.getHeight() - 2);
        l.setFont (getComboBoxFont (c));
    }
}
