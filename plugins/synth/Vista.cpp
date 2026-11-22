#include "Vista.h"
#include "BinaryData.h"

using namespace synth;
using namespace essenza;

namespace
{
    constexpr int larghezzaFinestra = 780, altezzaFinestra = 452;

    juce::Image immagineGufo()   { return juce::ImageCache::getFromMemory (RisorseSynth::gufo_png, RisorseSynth::gufo_pngSize); }
}

//==============================================================================
Oscilloscopio::Oscilloscopio (Elaborazione& e, juce::Image g) : elab (e), gufo (std::move (g)) {}

void Oscilloscopio::aggiorna()
{
    // Una copia in ordine, dal più vecchio al più recente.
    auto testa = elab.testaTraccia.load (std::memory_order_acquire);
    for (int i = 0; i < Elaborazione::lunghezzaTraccia; ++i)
        campioni[i] = elab.traccia[(testa + i) % Elaborazione::lunghezzaTraccia].load (std::memory_order_relaxed);

    picco = juce::jmax (leggi (elab.piccoUscita), picco * 0.85f);
    voci = elab.vociAttive.load();
    repaint();
}

void Oscilloscopio::paint (juce::Graphics& g)
{
    auto tutto = getLocalBounds().toFloat();
    g.setColour (colori::superficie.darker (0.25f));
    g.fillRoundedRectangle (tutto, 4.0f);
    auto a = tutto.reduced (8.0f);

    if (gufo.isValid())
    {
        auto lato = a.getHeight() * 0.95f;
        g.setOpacity (0.08f);
        g.drawImage (gufo, juce::Rectangle<float> (lato * gufo.getWidth() / gufo.getHeight(), lato).withCentre (a.getCentre()),
                     juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    g.setColour (colori::linea);
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());

    // Si mostrano 512 campioni, a partire da un passaggio per lo zero in salita: così l'onda sta ferma.
    constexpr int mostrati = 512;
    int inizio = Elaborazione::lunghezzaTraccia - mostrati;
    for (int i = Elaborazione::lunghezzaTraccia - mostrati; i > 1; --i)
        if (campioni[i - 1] <= 0.0f && campioni[i] > 0.0f) { inizio = i; break; }

    // Scala automatica, ma non sotto -30 dBFS: il silenzio resta piatto.
    auto scala = 1.0f / juce::jmax (0.03f, picco);
    juce::Path onda;
    for (int i = 0; i < mostrati; ++i)
    {
        auto x = a.getX() + a.getWidth() * (float) i / (float) (mostrati - 1);
        auto y = a.getCentreY() - juce::jlimit (-1.0f, 1.0f, campioni[inizio + i] * scala) * a.getHeight() * 0.45f;
        if (i == 0) onda.startNewSubPath (x, y);
        else        onda.lineTo (x, y);
    }
    g.setColour (colori::accento);
    g.strokePath (onda, juce::PathStrokeType (1.5f));

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    auto testo = juce::String (voci) + (voci == 1 ? " voce" : " voci");
    if (picco > 1.0e-4f)
        testo << "   " << numero (juce::Decibels::gainToDecibels (picco, -100.0f), 1) << " dBFS";
    g.drawText (testo, a.reduced (4.0f, 2.0f), juce::Justification::bottomRight);
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); }),
      oscilloscopio (e, immagineGufo()),
      manopole {
          // Oscillatori
          { id::semitoni2, "Semitoni 2" }, { id::fine2, "Fine 2" }, { id::larghezza, "Impulso" }, { id::livello1, "Livello 1" },
          { id::livello2, "Livello 2" }, { id::sub, "Sub" }, { id::rumore, "Rumore" },
          // Filtro
          { id::taglio, "Taglio" }, { id::risonanza, "Risonanza" }, { id::saturazione, "Saturazione" }, { id::inviluppo, "Inviluppo" },
          { id::tastiera, "Tastiera" }, { id::velFiltro, "Velocity" },
          // Inviluppo del filtro
          { id::fAttacco, "Attacco" }, { id::fDecadimento, "Decadimento" }, { id::fSostegno, "Sostegno" }, { id::fRilascio, "Rilascio" },
          // Inviluppo del volume
          { id::vAttacco, "Attacco" }, { id::vDecadimento, "Decadimento" }, { id::vSostegno, "Sostegno" }, { id::vRilascio, "Rilascio" },
          { id::velVolume, "Velocity" },
          // LFO
          { id::lfoVelocita, "Velocità" }, { id::lfoIntonazione, "Intonazione" }, { id::lfoFiltro, "Filtro" },
          { id::lfoLarghezza, "Impulso" }, { id::lfoVolume, "Volume" },
          // Voci
          { id::glide, "Glide" }, { id::unisono, "Unisono" }, { id::allargamento, "Allargamento" }, { id::ruota, "Ruota" },
          { id::chorus, "Chorus" }, { id::volume, "Volume" } },
      menu { { id::forma1, "1" }, { id::forma2, "2" }, { id::filtro, "" }, { id::lfoForma, "" }, { id::lfoSincro, "" }, { id::modo, "" } },
      sezioni { { "OSCILLATORI", 0, 7, 0, 2, {} }, { "FILTRO", 7, 6, 2, 1, {} }, { "INVILUPPO DEL FILTRO", 13, 4, 3, 0, {} },
                { "VOLUME", 17, 5, 3, 0, {} }, { "LFO", 22, 5, 3, 2, {} }, { "VOCI", 27, 6, 5, 1, {} } }
{
    setLookAndFeel (&stile);
    addAndMakeVisible (barra);
    addAndMakeVisible (oscilloscopio);

    for (auto& m : manopole)
    {
        preparaManopola (m.slider);
        m.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 70, 15);
        addAndMakeVisible (m.slider);
        m.attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, m.id, m.slider);
        if (auto* p = elab.parametri.getParameter (m.id))
            m.slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }

    for (auto& m : menu)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (elab.parametri.getParameter (m.id)))
            m.scelta.addItemList (p->choices, 1);
        addAndMakeVisible (m.scelta);
        m.attacco = std::make_unique<Attacco::ComboBoxAttachment> (elab.parametri, m.id, m.scelta);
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
    oscilloscopio.aggiorna();
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    disegnaTitolo (g, "Synth");

    for (auto& s : sezioni)
    {
        g.setColour (colori::superficie);
        g.fillRoundedRectangle (s.area.toFloat(), 4.0f);
        g.setColour (colori::secondario);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (s.titolo, s.area.reduced (10, 0).removeFromTop (26), juce::Justification::centredLeft);
    }

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    for (auto& [area, testo] : etichette)
        g.drawFittedText (testo, area, juce::Justification::centred, 1, 0.8f);
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    auto testa = r.removeFromTop (50).withTrimmedTop (12).withTrimmedBottom (12);
    barra.setBounds (testa.removeFromRight (340));
    r.removeFromBottom (12);

    constexpr int spazio = 8;
    auto altezzaFila = (r.getHeight() - 2 * spazio) / 3;

    // Ogni fila divide la larghezza in parti uguali per manopola; l'oscilloscopio vale quattro manopole.
    auto disponi = [&] (juce::Rectangle<int> fila, std::initializer_list<int> quali, int celleExtra)
    {
        int celle = celleExtra;
        for (auto i : quali) celle += sezioni[i].manopole;
        constexpr int bordo = 12;   // margine interno di una sezione, a destra più a sinistra
        auto cella = (fila.getWidth() - spazio * ((int) quali.size() - (celleExtra > 0 ? 0 : 1)) - bordo * (int) quali.size()) / celle;

        for (auto i : quali)
        {
            auto& s = sezioni[i];
            s.area = fila.removeFromLeft (cella * s.manopole + bordo);
            fila.removeFromLeft (spazio);

            auto dentro = s.area.reduced (6, 4);
            auto intestazione = dentro.removeFromTop (22);
            auto larghezzaTitolo = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (11.0f), s.titolo) + 12;
            intestazione.removeFromLeft (larghezzaTitolo);

            for (int m = s.primoMenu; m < s.primoMenu + s.menu; ++m)
            {
                auto& voce = menu[m];
                if (juce::String (voce.nome).isNotEmpty())
                    etichette.add ({ intestazione.removeFromLeft (12), voce.nome });
                auto larga = juce::jmin (130, intestazione.getWidth() / (s.primoMenu + s.menu - m));
                voce.scelta.setBounds (intestazione.removeFromLeft (larga - 4).reduced (0, 1));
                intestazione.removeFromLeft (4);
            }

            dentro.removeFromTop (4);
            for (int m = s.primaManopola; m < s.primaManopola + s.manopole; ++m)
            {
                auto c = dentro.removeFromLeft (cella);
                etichette.add ({ c.removeFromTop (14), juce::String::fromUTF8 (manopole[m].nome) });
                manopole[m].slider.setBounds (c.reduced (2, 0));
            }
        }
        return fila;
    };

    disponi (r.removeFromTop (altezzaFila), { 0, 1 }, 0);
    r.removeFromTop (spazio);
    auto resto = disponi (r.removeFromTop (altezzaFila), { 2, 3 }, 4);
    oscilloscopio.setBounds (resto);
    r.removeFromTop (spazio);
    disponi (r.removeFromTop (altezzaFila), { 4, 5 }, 0);
}
