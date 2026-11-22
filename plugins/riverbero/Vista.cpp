#include "Vista.h"
#include "BinaryData.h"

using namespace riverbero;

namespace
{
    constexpr int larghezzaFinestra = 600, altezzaFinestra = 330;
}

//==============================================================================
Coda::Coda (Elaborazione& e) : elab (e)
{
    gufo = juce::ImageCache::getFromMemory (RisorseRiverbero::gufo_png, RisorseRiverbero::gufo_pngSize);
}

void Coda::paint (juce::Graphics& g)
{
    auto tutto = getLocalBounds().toFloat();
    g.setColour (colori::superficie.darker (0.25f));
    g.fillRoundedRectangle (tutto, 4.0f);

    auto a = tutto.withTrimmedBottom (16.0f).reduced (10.0f, 8.0f);

    if (gufo.isValid())
    {
        auto lato = a.getHeight() * 0.95f;
        g.setOpacity (0.08f);
        g.drawImage (gufo, juce::Rectangle<float> (lato * gufo.getWidth() / gufo.getHeight(), lato).withCentre (a.getCentre()),
                     juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    auto secondiCoda = coda (elab.valore (id::dimensione), elab.valore (id::smorzamento));
    auto pre = elab.valore (id::preRitardo);
    auto larghezza = elab.valore (id::larghezza);
    auto alti = elab.valore (id::tagliaAlti);
    auto mix = elab.valore (id::mix);

    // Scala del tempo: un po' oltre la coda, arrotondata al mezzo secondo.
    auto fine = juce::jmax (1.0f, std::ceil ((pre + secondiCoda) * 1.15f * 2.0f) / 2.0f);
    auto xDaTempo = [&] (float t) { return a.getX() + a.getWidth() * t / fine; };

    g.setFont (juce::FontOptions (10.0f));
    auto passo = fine > 6.0f ? 2.0f : fine > 2.5f ? 1.0f : 0.5f;
    for (auto t = 0.0f; t <= fine + 0.001f; t += passo)
    {
        auto x = xDaTempo (t);
        g.setColour (colori::linea);
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (colori::secondario);
        g.drawText (numero (t, passo < 1.0f ? 1 : 0) + " s", juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ x, a.getBottom() + 10.0f }),
                    juce::Justification::centred);
    }

    // La coda è simmetrica attorno al centro: sopra il sinistro, sotto il destro. Più larghezza, più si apre.
    auto centro = a.getCentreY();
    auto meta = a.getHeight() * 0.5f * (0.35f + 0.65f * larghezza);
    juce::Path forma;
    forma.startNewSubPath (xDaTempo (pre), centro);

    // L'ampiezza scende come una vera coda (-60 dB alla fine), disegnata in radice perché la fine resti visibile.
    auto altezza = [&] (float t)
    {
        auto salita = juce::jmin (1.0f, t / 0.015f);
        return meta * salita * std::pow (10.0f, -60.0f * t / secondiCoda / 40.0f);
    };

    const int punti = 160;
    for (int i = 0; i <= punti; ++i)
    {
        auto t = secondiCoda * (float) i / punti;
        forma.lineTo (xDaTempo (pre + t), centro - altezza (t));
    }
    for (int i = punti; i >= 0; --i)
    {
        auto t = secondiCoda * (float) i / punti;
        forma.lineTo (xDaTempo (pre + t), centro + altezza (t));
    }
    forma.closeSubPath();

    // Colore: dal bruno (alti tagliati) all'oro chiaro (aperto). Più mix, più pieno.
    auto chiarezza = (float) (std::log (alti / 1000.0f) / std::log (20.0f));
    auto colore = juce::Colour (0xff8a4b22).interpolatedWith (colori::accento, juce::jmin (1.0f, chiarezza * 1.6f))
                                          .interpolatedWith (colori::chiaro, juce::jmax (0.0f, chiarezza - 0.6f));
    g.setGradientFill (juce::ColourGradient (colore.withAlpha (0.25f + 0.45f * juce::jmin (1.0f, mix * 2.0f)), xDaTempo (pre), centro,
                                             colore.withAlpha (0.05f), xDaTempo (pre + secondiCoda), centro, false));
    g.fillPath (forma);

    // Le prime riflessioni: righe sottili sparse nei primi 120 ms, sempre le stesse.
    juce::Random caso (7);
    g.setColour (colore.withAlpha (0.55f));
    for (int i = 0; i < 28; ++i)
    {
        auto t = 0.12f * caso.nextFloat() * caso.nextFloat();
        auto h = altezza (t) * (0.4f + 0.6f * caso.nextFloat());
        auto sopra = caso.nextBool();
        auto x = xDaTempo (pre + t);
        g.drawLine (x, centro, x, sopra ? centro - h : centro + h, 1.0f);
    }

    g.setColour (colore);
    g.strokePath (forma, juce::PathStrokeType (1.5f));

    // Il pre-ritardo: una linea sottile dall'inizio.
    g.setColour (colori::secondario);
    g.drawLine (a.getX(), centro, xDaTempo (pre), centro, 1.0f);

    g.setColour (colori::chiaro);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Coda " + numero (secondiCoda, 1) + " s", a.reduced (6.0f, 2.0f), juce::Justification::topRight);
    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("L", a.reduced (6.0f, 2.0f), juce::Justification::topLeft);
    g.drawText ("R", a.reduced (6.0f, 2.0f), juce::Justification::bottomLeft);
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e), coda (e),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); }),
      manopole { { id::dimensione, "Dimensione" }, { id::smorzamento, "Smorzamento" }, { id::larghezza, "Larghezza" },
                 { id::preRitardo, "Pre-ritardo" }, { id::tagliaBassi, "Taglio bassi" }, { id::tagliaAlti, "Taglio alti" },
                 { id::mix, "Mix" } }
{
    setLookAndFeel (&stile);
    addAndMakeVisible (coda);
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
    float somma = 0.0f;
    auto& tutti = elab.getParameters();
    for (int i = 0; i < tutti.size(); ++i)
        somma += tutti[i]->getValue() * (float) (i + 1);

    if (somma != firma)
    {
        firma = somma;
        coda.repaint();
    }
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    essenza::disegnaTitolo (g, "Riverbero");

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
    coda.setBounds (r);

    auto larghezza = fila.getWidth() / (int) std::size (manopole);
    for (auto& m : manopole)
    {
        auto cella = fila.removeFromLeft (larghezza);
        etichette.add ({ cella.removeFromTop (14), juce::String::fromUTF8 (m.nome) });
        m.slider.setBounds (cella.reduced (4, 0));
    }
}
