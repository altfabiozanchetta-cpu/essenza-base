#include "Vista.h"
#include "BinaryData.h"

using namespace campionatore;
using namespace essenza;

namespace
{
    constexpr int larghezzaFinestra = 760, altezzaFinestra = 460;
    constexpr float margineBordo = 6.0f;   // px: quanto vicino al bordo si può prenderlo

    void imposta (Elaborazione& e, const char* id, float valore0a1)
    {
        if (auto* p = e.parametri.getParameter (id))
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, valore0a1));
    }

    void gesto (Elaborazione& e, const char* id, bool inizia)
    {
        if (auto* p = e.parametri.getParameter (id))
        {
            if (inizia) p->beginChangeGesture();
            else        p->endChangeGesture();
        }
    }
}

//==============================================================================
float Onda::xDi (float f) const          { return 1.0f + f * (float) (getWidth() - 2); }
float Onda::frazioneDi (float x) const   { return juce::jlimit (0.0f, 1.0f, (x - 1.0f) / (float) juce::jmax (1, getWidth() - 2)); }

const char* Onda::bordoVicino (float x) const
{
    if (elab.campione() == nullptr)
        return nullptr;
    auto di = std::abs (x - xDi (elab.valore (id::inizio))), df = std::abs (x - xDi (elab.valore (id::fine)));
    if (juce::jmin (di, df) > margineBordo)
        return nullptr;
    return di <= df ? id::inizio : id::fine;
}

void Onda::aggiorna()
{
    auto t = elab.testina.load();
    auto c = elab.campione();
    if (t != testina || c.get() != disegnato)
    {
        testina = t;
        disegnato = c.get();
        repaint();
    }
}

void Onda::paint (juce::Graphics& g)
{
    auto a = getLocalBounds().toFloat();
    g.setColour (colori::superficie);
    g.fillRoundedRectangle (a, 4.0f);

    auto c = elab.campione();
    if (c == nullptr)
    {
        g.setColour (colori::secondario);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Trascina qui un file audio, oppure «Apri...».\n"
                          "In Essenza: clic destro su una clip → «Manda al campionatore»."_u,
                          getLocalBounds().reduced (12), juce::Justification::centred, 3);
        g.setColour (colori::linea.brighter (0.3f));
        g.drawRoundedRectangle (a.reduced (0.5f), 4.0f, 1.0f);
        return;
    }

    auto inizio = elab.valore (id::inizio), fine = elab.valore (id::fine);
    auto xi = xDi (juce::jmin (inizio, fine)), xf = xDi (juce::jmax (inizio, fine));
    auto loop = elab.valore (id::loop) > 0.5f;

    // La zona che suona, poi la forma d'onda: piena dentro, smorta fuori.
    g.setColour ((loop ? colori::accento : colori::chiaro).withAlpha (0.07f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xi, a.getY(), xf, a.getBottom()));

    auto centro = a.getCentreY(), mezza = a.getHeight() * 0.45f;
    auto colonne = (int) c->panoramica.size();
    auto larghezza = juce::jmax (1, getWidth() - 2);
    for (int x = 0; x < larghezza; ++x)
    {
        auto k0 = x * colonne / larghezza, k1 = juce::jmax (k0 + 1, (x + 1) * colonne / larghezza);
        float mn = 0.0f, mx = 0.0f;
        for (int k = k0; k < k1 && k < colonne; ++k)
        {
            mn = juce::jmin (mn, c->panoramica[(size_t) k].first);
            mx = juce::jmax (mx, c->panoramica[(size_t) k].second);
        }
        auto px = 1.0f + (float) x;
        auto dentro = px >= xi && px <= xf;
        g.setColour (dentro ? colori::accento.withAlpha (0.85f) : colori::secondario.withAlpha (0.35f));
        g.drawVerticalLine ((int) px, centro - juce::jmin (1.0f, mx) * mezza, centro - juce::jmax (-1.0f, mn) * mezza + 1.0f);
    }

    // I bordi, con il tempo.
    g.setFont (juce::FontOptions (10.0f));
    auto bordo = [&] (float f, bool sinistra)
    {
        auto x = xDi (f);
        g.setColour (colori::chiaro);
        g.drawLine (x, a.getY(), x, a.getBottom(), 1.5f);
        auto testo = tempo (f * c->secondi());
        auto r = sinistra ? juce::Rectangle<float> (x + 3.0f, a.getY() + 2.0f, 70.0f, 12.0f)
                          : juce::Rectangle<float> (x - 73.0f, a.getY() + 2.0f, 70.0f, 12.0f);
        g.setColour (colori::secondario);
        g.drawText (testo, r, sinistra ? juce::Justification::centredLeft : juce::Justification::centredRight);
    };
    bordo (juce::jmin (inizio, fine), true);
    bordo (juce::jmax (inizio, fine), false);

    if (testina >= 0.0f)
    {
        g.setColour (colori::chiaro.withAlpha (0.8f));
        g.drawVerticalLine ((int) xDi (testina), a.getY(), a.getBottom());
    }

    g.setColour (colori::linea.brighter (0.3f));
    g.drawRoundedRectangle (a.reduced (0.5f), 4.0f, 1.0f);
}

void Onda::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (bordoVicino ((float) e.x) != nullptr ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void Onda::mouseDown (const juce::MouseEvent& e)
{
    trascinato = bordoVicino ((float) e.x);
    if (trascinato != nullptr)
        gesto (elab, trascinato, true);
    else if (elab.campione() != nullptr)
    {
        suona = true;
        elab.provaGiu.store (1);
    }
}

void Onda::mouseDrag (const juce::MouseEvent& e)
{
    if (trascinato == nullptr)
        return;
    imposta (elab, trascinato, frazioneDi ((float) e.x));
    repaint();
}

void Onda::mouseUp (const juce::MouseEvent&)
{
    if (trascinato != nullptr)
        gesto (elab, trascinato, false);
    trascinato = nullptr;
    if (suona)
        elab.provaSu.store (1);
    suona = false;
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); }),
      onda (e),
      gufo (juce::ImageCache::getFromMemory (RisorseCampionatore::gufo_png, RisorseCampionatore::gufo_pngSize))
{
    setLookAndFeel (&stile);
    addAndMakeVisible (barra);
    addAndMakeVisible (onda);
    addAndMakeVisible (apriPulsante);
    addAndMakeVisible (togliPulsante);
    apriPulsante.onClick = [this] { apri(); };
    togliPulsante.onClick = [this] { elab.togli(); repaint(); };

    for (auto* b : { &loop, &intero })
    {
        addAndMakeVisible (*b);
        b->setColour (juce::ToggleButton::textColourId, colori::testo);
        b->setColour (juce::ToggleButton::tickColourId, colori::accento);
        b->setColour (juce::ToggleButton::tickDisabledColourId, colori::secondario);
    }
    loop.setTooltip ("Ripete da inizio a fine finché il tasto resta giù");
    intero.setTooltip ("Suona fino alla fine anche lasciando il tasto");
    attaccoLoop = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, id::loop, loop);
    attaccoIntero = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, id::intero, intero);
    loop.onStateChange = [this] { onda.repaint(); };

    auto aggiungi = [this] (juce::String i, juce::String nome)
    {
        auto* m = manopole.add (new Manopola { i, nome, {}, {} });
        preparaManopola (m->slider);
        m->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 72, 15);
        addAndMakeVisible (m->slider);
        m->attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, i, m->slider);
        if (auto* p = elab.parametri.getParameter (i))
            m->slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        m->slider.onValueChange = [this] { onda.repaint(); };
    };
    aggiungi (id::nota, "Nota");
    aggiungi (id::accordatura, "Accordatura");
    aggiungi (id::inizio, "Inizio");
    aggiungi (id::fine, "Fine");
    aggiungi (id::attacco, "Attacco");
    aggiungi (id::decadimento, "Decadimento");
    aggiungi (id::sostegno, "Sostegno");
    aggiungi (id::rilascio, "Rilascio");
    aggiungi (id::velocita, "Velocità"_u);
    aggiungi (id::volume, "Volume");

    setSize (larghezzaFinestra, altezzaFinestra);
    startTimerHz (30);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::apri()
{
    scelta = std::make_unique<juce::FileChooser> ("Un file audio per il campionatore", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    scelta->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this] (const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile())
                                 elab.carica (f, 0.0, 0.0);
                             repaint();
                         });
}

bool Vista::isInterestedInFileDrag (const juce::StringArray& file)
{
    for (auto& f : file)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"))
            return true;
    return false;
}

void Vista::filesDropped (const juce::StringArray& file, int, int)
{
    sopra = false;
    for (auto& f : file)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"))
        {
            elab.carica (juce::File (f), 0.0, 0.0);
            break;
        }
    repaint();
}

void Vista::timerCallback()
{
    onda.aggiorna();

    auto nome = elab.descrizione();
    if (nome != nomeMostrato)
    {
        nomeMostrato = nome;
        repaint (areaNome);
    }

    auto adesso = leggi (elab.piccoUscita);
    auto prima = picco;
    picco = juce::jmax (adesso, picco * 0.9f);
    if (std::abs (picco - prima) > 1.0e-4f)
        repaint (areaPicco);
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    disegnaTitolo (g, "Campionatore");

    g.setFont (juce::FontOptions (13.0f));
    g.setColour (elab.errore.isNotEmpty() ? colori::rosso : colori::testo);
    g.drawFittedText (nomeMostrato, areaNome, juce::Justification::centredLeft, 1, 0.8f);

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

    g.setColour (picco > 0.99f ? colori::rosso : colori::secondario);
    g.drawText (picco > 1.0e-4f ? numero (juce::Decibels::gainToDecibels (picco), 1) + " dBFS" : juce::String ("-"), areaPicco,
                juce::Justification::centred);

    if (sopra)
    {
        g.setColour (colori::accento);
        g.drawRect (getLocalBounds(), 2);
    }
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    auto testa = r.removeFromTop (50).withTrimmedTop (12).withTrimmedBottom (12);
    barra.setBounds (testa.removeFromRight (340));
    r.removeFromBottom (12);

    auto riga = r.removeFromTop (28);
    apriPulsante.setBounds (riga.removeFromLeft (80).reduced (0, 2));
    riga.removeFromLeft (6);
    togliPulsante.setBounds (riga.removeFromLeft (64).reduced (0, 2));
    riga.removeFromLeft (12);
    areaNome = riga;

    r.removeFromTop (8);
    onda.setBounds (r.removeFromTop (150));
    r.removeFromTop (10);

    // Le manopole su due file da cinque; a destra Loop, Intero, il gufo e il picco.
    auto destra = r.removeFromRight (110);
    auto altezza = r.getHeight() / 2;
    auto larghezza = r.getWidth() / 5;
    for (int fila = 0; fila < 2; ++fila)
    {
        auto f = r.removeFromTop (altezza);
        for (int k = 0; k < 5; ++k)
        {
            auto& m = *manopole[fila * 5 + k];
            auto cella = f.removeFromLeft (larghezza);
            if (fila > 0)
                cella.removeFromTop (10);   // stacco dal valore della manopola sopra
            etichette.add ({ cella.removeFromTop (14), m.nome });
            m.slider.setBounds (cella.reduced (8, 0));
        }
    }

    destra.removeFromTop (6);
    loop.setBounds (destra.removeFromTop (26).withTrimmedLeft (14));
    intero.setBounds (destra.removeFromTop (26).withTrimmedLeft (14));
    areaPicco = destra.removeFromBottom (20);
    areaGufo = destra.reduced (14, 8);
}
