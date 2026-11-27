#include "Vista.h"

using namespace spettro;

namespace
{
    constexpr int larghezzaFinestra = 900, altezzaFinestra = 540;
}

Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e), spettro (e),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); })
{
    setLookAndFeel (&stile);

    addAndMakeVisible (spettro);
    addAndMakeVisible (vuSinistro);
    addAndMakeVisible (vuDestro);

    manopola (sensibilita, id::sensibilita, aSensibilita);
    manopola (decadimento, id::decadimento, aDecadimento);
    manopola (riferimento, id::riferimento, aRiferimento);
    sensibilita.setDoubleClickReturnValue (true, 0.0);
    decadimento.setDoubleClickReturnValue (true, 24.0);
    riferimento.setDoubleClickReturnValue (true, -18.0);

    menu (modo, sceltaModo(), id::modo, aModo);
    menu (canali, sceltaCanali(), id::canali, aCanali);
    menu (colori, sceltaColori(), id::colori, aColori);
    menu (dinamica, sceltaDinamica(), id::dinamica, aDinamica);
    menu (picco, sceltaPicco(), id::picco, aPicco);

    addAndMakeVisible (gufo);
    aGufo = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, id::gufo, gufo);

    addAndMakeVisible (barra);

    setSize (larghezzaFinestra, altezzaFinestra);
    ultimo = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (50);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::manopola (juce::Slider& s, const char* id, std::unique_ptr<Attacco::SliderAttachment>& attacco)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 90, 16);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
    attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, id, s);
}

void Vista::menu (juce::ComboBox& c, const juce::StringArray& scelte, const char* id, std::unique_ptr<Attacco::ComboBoxAttachment>& attacco)
{
    c.addItemList (scelte, 1);
    addAndMakeVisible (c);
    attacco = std::make_unique<Attacco::ComboBoxAttachment> (elab.parametri, id, c);
}

//==============================================================================
void Vista::timerCallback()
{
    auto adesso = juce::Time::getMillisecondCounterHiRes();
    auto secondi = (float) juce::jlimit (0.0, 0.1, (adesso - ultimo) * 0.001);
    ultimo = adesso;

    spettro.aggiorna (secondi);

    auto rif = elab.valore (id::riferimento);
    vuSinistro.aggiorna (Elaborazione::leggi (elab.efficace[0]), Elaborazione::leggi (elab.piccoCampione[0]), rif, secondi);
    vuDestro.aggiorna   (Elaborazione::leggi (elab.efficace[1]), Elaborazione::leggi (elab.piccoCampione[1]), rif, secondi);
}

//==============================================================================
void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("ESSENZA", 16, 8, 120, 12, juce::Justification::centredLeft);
    g.setColour (colori::chiaro);
    g.setFont (juce::FontOptions (21.0f).withStyle ("Light"));
    g.drawText ("Spettro", 16, 18, 200, 24, juce::Justification::centredLeft);

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    for (auto& [area, testo] : etichette)
        g.drawText (testo, area, juce::Justification::centred);
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    // In alto: preset.
    auto testa = r.removeFromTop (50).withTrimmedTop (12).withTrimmedBottom (10);
    barra.setBounds (testa.removeFromRight (390));

    r.removeFromBottom (14);
    auto basso = r.removeFromBottom (172);
    r.removeFromBottom (12);
    spettro.setBounds (r);

    vuSinistro.setBounds (basso.removeFromLeft (250));
    basso.removeFromLeft (10);
    vuDestro.setBounds (basso.removeFromLeft (250));
    basso.removeFromLeft (14);

    // Tre manopole in fila, sotto i menu in due righe da tre.
    auto manopole = basso.removeFromTop (88);
    auto larghezzaManopola = manopole.getWidth() / 3;
    std::pair<juce::Slider*, const char*> elencoManopole[] = { { &sensibilita, "Sensibilità" }, { &decadimento, "Decadimento" },
                                                               { &riferimento, "0 VU" } };
    for (auto& [s, nome] : elencoManopole)
    {
        auto cella = manopole.removeFromLeft (larghezzaManopola);
        etichette.add ({ cella.removeFromTop (13), juce::String::fromUTF8 (nome) });
        s->setBounds (cella);
    }

    basso.removeFromTop (6);
    auto larghezzaMenu = (basso.getWidth() - 12) / 3;
    std::pair<juce::Component*, const char*> elencoMenu[] = { { &modo, "Modo" }, { &colori, "Colori" }, { &canali, "Canali" },
                                                              { &dinamica, "Dinamica" }, { &picco, "Tenuta picco" }, { &gufo, "" } };
    for (int riga = 0; riga < 2; ++riga)
    {
        auto fila = basso.removeFromTop (38);
        for (int colonna = 0; colonna < 3; ++colonna)
        {
            auto& [componente, nome] = elencoMenu[riga * 3 + colonna];
            auto cella = fila.removeFromLeft (larghezzaMenu);
            fila.removeFromLeft (6);
            etichette.add ({ cella.removeFromTop (14), nome });
            componente->setBounds (cella.withHeight (22));
        }
    }
}
