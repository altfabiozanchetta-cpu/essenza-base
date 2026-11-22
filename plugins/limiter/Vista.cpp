#include "Vista.h"
#include "BinaryData.h"

using namespace limiter;
using namespace essenza;

namespace
{
    constexpr int larghezzaFinestra = 560, altezzaFinestra = 340;

    juce::Image gufo()   { return juce::ImageCache::getFromMemory (RisorseLimiter::gufo_png, RisorseLimiter::gufo_pngSize); }
}

Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e), storia (gufo(), 12.0f),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); }),
      manopole { { id::ingresso, "Ingresso" }, { id::tetto, "Tetto" }, { id::rilascio, "Rilascio" } }
{
    setLookAndFeel (&stile);
    addAndMakeVisible (storia);
    addAndMakeVisible (barra);

    for (auto& m : manopole)
    {
        preparaManopola (m.slider);
        addAndMakeVisible (m.slider);
        m.attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, m.id, m.slider);
        if (auto* p = elab.parametri.getParameter (m.id))
            m.slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }

    setSize (larghezzaFinestra, altezzaFinestra);
    startTimerHz (30);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::timerCallback()
{
    auto ingresso = leggi (elab.piccoIngresso);
    auto uscita = leggi (elab.piccoUscita);
    auto rid = leggi (elab.riduzione);

    storia.aggiungi (juce::Decibels::gainToDecibels (ingresso, -100.0f), rid);

    if (uscita > massimoUscita || rid > massimaRiduzione)
    {
        massimoUscita = juce::jmax (massimoUscita, uscita);
        massimaRiduzione = juce::jmax (massimaRiduzione, rid);
        repaint (areaLetture);
    }
}

void Vista::mouseDown (const juce::MouseEvent& e)
{
    if (areaLetture.contains (e.getPosition()))
    {
        massimoUscita = massimaRiduzione = 0.0f;
        repaint (areaLetture);
    }
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    disegnaTitolo (g, "Limiter");

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    for (auto& [area, testo] : etichette)
        g.drawText (testo, area, juce::Justification::centred);

    // Le due letture, una sopra l'altra.
    auto a = areaLetture;
    g.setColour (colori::superficie);
    g.fillRoundedRectangle (a.toFloat(), 4.0f);
    a.reduce (10, 8);

    auto uscitaDb = juce::Decibels::gainToDecibels (massimoUscita, -100.0f);
    std::pair<juce::String, juce::String> righe[] = {
        { "Picco in uscita", massimoUscita > 0.0f ? numero (uscitaDb, 1) + " dBFS" : "-" },
        { "Riduzione massima", numero (massimaRiduzione, 1) + " dB" } };

    auto altezza = a.getHeight() / 2;
    for (auto& [nome, valore] : righe)
    {
        auto riga = a.removeFromTop (altezza);
        g.setColour (colori::secondario);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (nome, riga.removeFromTop (14), juce::Justification::centredLeft);
        g.setColour (colori::chiaro);
        g.setFont (juce::FontOptions (17.0f));
        g.drawText (valore, riga.removeFromTop (22), juce::Justification::centredLeft);
    }
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    auto testa = r.removeFromTop (50).withTrimmedTop (12).withTrimmedBottom (12);
    barra.setBounds (testa.removeFromRight (340));

    r.removeFromBottom (12);
    auto fila = r.removeFromBottom (94);
    r.removeFromBottom (10);
    storia.setBounds (r);

    areaLetture = fila.removeFromRight (170).withTrimmedTop (4);
    fila.removeFromRight (10);

    auto larghezza = fila.getWidth() / (int) std::size (manopole);
    for (auto& m : manopole)
    {
        auto cella = fila.removeFromLeft (larghezza);
        etichette.add ({ cella.removeFromTop (14), juce::String::fromUTF8 (m.nome) });
        m.slider.setBounds (cella.reduced (4, 0));
    }
}
