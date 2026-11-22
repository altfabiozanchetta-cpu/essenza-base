#include "Vista.h"
#include "BinaryData.h"

using namespace batteria;
using namespace essenza;

namespace
{
    constexpr int larghezzaFinestra = 720, altezzaFinestra = 470;
}

//==============================================================================
void Pad::aggiorna()
{
    auto colpo = leggi (elab.colpi[pezzo]);
    auto prima = luce;
    luce = juce::jmax (colpo, luce * 0.8f);
    if (luce < 0.02f) luce = 0.0f;
    if (luce != prima)
        repaint();
}

void Pad::paint (juce::Graphics& g)
{
    auto a = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (colori::superficie.brighter (0.08f));
    g.fillRoundedRectangle (a, 5.0f);
    if (luce > 0.0f)
    {
        g.setColour (colori::accento.withAlpha (0.25f + 0.6f * luce));
        g.fillRoundedRectangle (a, 5.0f);
    }
    g.setColour (colori::linea.brighter (0.3f));
    g.drawRoundedRectangle (a, 5.0f, 1.0f);

    auto testo = a.reduced (4.0f);
    g.setColour (luce > 0.3f ? colori::fondo : colori::chiaro);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (juce::String::fromUTF8 (descrizioni[pezzo].nome), testo.removeFromTop (testo.getHeight() * 0.65f).toNearestInt(),
                      juce::Justification::centred, 2, 0.85f);
    g.setColour (luce > 0.3f ? colori::fondo : colori::secondario);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (juce::String (descrizioni[pezzo].nota), testo, juce::Justification::centredTop);
}

void Pad::mouseDown (const juce::MouseEvent& e)
{
    // Più in alto si clicca, più forte.
    auto v = 1.0f - 0.7f * juce::jlimit (0.0f, 1.0f, (float) e.y / (float) juce::jmax (1, getHeight()));
    elab.richieste[pezzo].store (v);
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); }),
      gufo (juce::ImageCache::getFromMemory (RisorseBatteria::gufo_png, RisorseBatteria::gufo_pngSize))
{
    setLookAndFeel (&stile);
    addAndMakeVisible (barra);

    auto aggiungi = [this] (juce::String id, juce::String nome)
    {
        auto* m = manopole.add (new Manopola { id, nome, {}, {} });
        preparaManopola (m->slider);
        m->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 66, 15);
        addAndMakeVisible (m->slider);
        m->attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, id, m->slider);
        if (auto* p = elab.parametri.getParameter (id))
            m->slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    };

    for (int i = 0; i < pezzi; ++i)
    {
        addAndMakeVisible (pad.add (new Pad (elab, i)));
        aggiungi (id::livello (i), "Livello");
        aggiungi (id::accordatura (i), "Accordatura");
        aggiungi (id::lunghezza (i), "Lunghezza");
    }
    aggiungi (id::grinta, "Grinta");
    aggiungi (id::volume, "Volume");

    setSize (larghezzaFinestra, altezzaFinestra);
    startTimerHz (30);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::timerCallback()
{
    for (auto* p : pad)
        p->aggiorna();

    auto adesso = leggi (elab.piccoUscita);
    auto prima = picco;
    picco = juce::jmax (adesso, picco * 0.9f);
    if (std::abs (picco - prima) > 1.0e-4f)
        repaint (areaPicco);
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    disegnaTitolo (g, "Batteria");

    if (gufo.isValid())
    {
        g.setOpacity (0.35f);
        g.drawImage (gufo, areaGufo.toFloat(), juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    for (auto& [area, testo] : etichette)
        g.drawFittedText (testo, area, juce::Justification::centred, 1, 0.8f);

    // Il picco in uscita, sotto il volume.
    g.setColour (picco > 0.99f ? colori::rosso : colori::secondario);
    g.drawText (picco > 1.0e-4f ? numero (juce::Decibels::gainToDecibels (picco), 1) + " dBFS" : juce::String ("-"), areaPicco,
                juce::Justification::centred);
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    auto testa = r.removeFromTop (50).withTrimmedTop (12).withTrimmedBottom (12);
    barra.setBounds (testa.removeFromRight (340));
    r.removeFromBottom (12);

    auto larghezza = r.getWidth() / (pezzi + 1);
    auto altezzaPad = 64;
    auto altezzaManopola = (r.getHeight() - altezzaPad - 8) / 3;

    auto disponiManopola = [&] (Manopola& m, juce::Rectangle<int> cella)
    {
        cella.removeFromTop (8);   // stacco dal valore della manopola sopra
        etichette.add ({ cella.removeFromTop (14), m.nome });
        m.slider.setBounds (cella.reduced (6, 0));
    };

    for (int i = 0; i < pezzi; ++i)
    {
        auto colonna = r.removeFromLeft (larghezza);
        pad[i]->setBounds (colonna.removeFromTop (altezzaPad).reduced (3, 0));
        colonna.removeFromTop (8);
        for (int k = 0; k < 3; ++k)
            disponiManopola (*manopole[i * 3 + k], colonna.removeFromTop (altezzaManopola));
    }

    // L'ultima colonna: il gufo al posto del pad, poi grinta e volume, poi il picco.
    auto colonna = r;
    areaGufo = colonna.removeFromTop (altezzaPad).reduced (8, 2);
    colonna.removeFromTop (8);
    disponiManopola (*manopole[pezzi * 3], colonna.removeFromTop (altezzaManopola));
    disponiManopola (*manopole[pezzi * 3 + 1], colonna.removeFromTop (altezzaManopola));
    areaPicco = colonna.removeFromTop (20);
}
