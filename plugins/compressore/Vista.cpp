#include "Vista.h"
#include "BinaryData.h"

using namespace compressore;

namespace
{
    constexpr int larghezzaFinestra = 640, altezzaFinestra = 340;
    constexpr float fondoScala = -60.0f;

    juce::Image gufo()   { return juce::ImageCache::getFromMemory (RisorseCompressore::gufo_png, RisorseCompressore::gufo_pngSize); }
}

//==============================================================================
Trasferimento::Trasferimento (Elaborazione& e) : elab (e) {}

void Trasferimento::paint (juce::Graphics& g)
{
    auto tutto = getLocalBounds().toFloat();
    g.setColour (colori::superficie.darker (0.25f));
    g.fillRoundedRectangle (tutto, 4.0f);

    auto a = tutto.reduced (10.0f);
    auto x = [&] (float db) { return a.getX() + a.getWidth() * (db - fondoScala) / -fondoScala; };
    auto y = [&] (float db) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db - fondoScala) / -fondoScala); };

    g.setColour (colori::linea);
    for (auto db = -48.0f; db < 0.0f; db += 12.0f)
    {
        g.drawVerticalLine ((int) x (db), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) y (db), a.getX(), a.getRight());
    }

    // La diagonale: senza compressione.
    g.setColour (colori::linea.brighter (0.4f));
    g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 1.0f);

    auto soglia = elab.valore (id::soglia), rapporto = elab.valore (id::rapporto), ginocchio = elab.valore (id::ginocchio);
    auto compenso = elab.valore (id::guadagno), mix = elab.valore (id::mix);

    // Quello che esce davvero, compenso e mix compresi.
    auto esce = [&] (float dentro)
    {
        auto compresso = juce::Decibels::decibelsToGain (uscitaDb (dentro, soglia, rapporto, ginocchio) - dentro + compenso);
        return dentro + juce::Decibels::gainToDecibels ((1.0f - mix) + mix * compresso);
    };

    juce::Path curva;
    for (auto db = fondoScala; db <= 0.0f; db += 0.5f)
    {
        if (db == fondoScala) curva.startNewSubPath (x (db), y (esce (db)));
        else                  curva.lineTo (x (db), y (esce (db)));
    }
    g.saveState();
    g.reduceClipRegion (a.toNearestInt());
    g.setColour (colori::accento);
    g.strokePath (curva, juce::PathStrokeType (2.0f));
    g.restoreState();

    // La soglia.
    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (10.0f));
    g.drawVerticalLine ((int) x (soglia), y (soglia) - 4.0f, a.getBottom());
    g.drawText ("soglia", juce::Rectangle<float> (60.0f, 12.0f).withCentre ({ x (soglia), a.getBottom() - 8.0f }), juce::Justification::centred);

    if (livello > fondoScala)
    {
        auto p = juce::Point<float> (x (juce::jmin (0.0f, livello)), y (esce (juce::jmin (0.0f, livello))));
        g.setColour (colori::chiaro);
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (p));
    }
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e), trasferimento (e), storia (gufo(), 24.0f),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); }),
      manopole { { id::soglia, "Soglia" }, { id::rapporto, "Rapporto" }, { id::ginocchio, "Ginocchio" },
                 { id::attacco, "Attacco" }, { id::rilascio, "Rilascio" }, { id::guadagno, "Guadagno" }, { id::mix, "Mix" } }
{
    setLookAndFeel (&stile);
    addAndMakeVisible (trasferimento);
    addAndMakeVisible (storia);
    addAndMakeVisible (barra);

    for (auto& m : manopole)
    {
        essenza::preparaManopola (m.slider);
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
    // Sale subito, scende di 20 dB al secondo: si legge senza che sfarfalli.
    auto adessoPicco = juce::Decibels::gainToDecibels (essenza::leggi (elab.piccoIngresso), -100.0f);
    auto adessoRiduzione = essenza::leggi (elab.riduzione);
    picco = juce::jmax (adessoPicco, picco - 20.0f / 30.0f);
    riduzione = juce::jmax (adessoRiduzione, riduzione - 20.0f / 30.0f, 0.0f);

    trasferimento.mostraLivello (picco);
    storia.aggiungi (adessoPicco, adessoRiduzione);
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    essenza::disegnaTitolo (g, "Compressore");

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    for (auto& [area, testo] : etichette)
        g.drawText (testo, area, juce::Justification::centred);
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

    trasferimento.setBounds (r.removeFromLeft (r.getHeight()));
    r.removeFromLeft (10);
    storia.setBounds (r);

    auto larghezza = fila.getWidth() / (int) std::size (manopole);
    for (auto& m : manopole)
    {
        auto cella = fila.removeFromLeft (larghezza);
        etichette.add ({ cella.removeFromTop (14), juce::String::fromUTF8 (m.nome) });
        m.slider.setBounds (cella.reduced (4, 0));
    }
}
