#include "Vista.h"
#include "BinaryData.h"

using namespace monitor;
using namespace essenza;

namespace
{
    constexpr int larghezzaFinestra = 860, altezzaFinestra = 540;
    constexpr int altezzaRiga = 16;

    const juce::Colour fondoTerminale { 0xff0b0c0d };
    const juce::Colour fosforo        { 0xff86d19a };

    // Le colonne del terminale, in caratteri.
    struct Colonna { const char* titolo; int caratteri; };
    const Colonna colonne[] = {
        { "ORA", 13 }, { "TEMPO", 10 }, { "BATTUTA", 10 }, { "CH", 4 }, { "TIPO", 10 }, { "DATI", 11 }, { "VALORE", 30 } };

    // I tipi nei contatori, nell'ordine dei filtri.
    const Tipo tipiContati[] = {
        Tipo::notaOn, Tipo::notaOff, Tipo::cc, Tipo::pitchBend, Tipo::aftertouch, Tipo::pressionePoli, Tipo::programma,
        Tipo::sysex, Tipo::start, Tipo::stop, Tipo::continua, Tipo::clock, Tipo::sensing, Tipo::sistema };
}

//==============================================================================
void Vista::Interruttore::paintButton (juce::Graphics& g, bool sopra, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    auto acceso = getToggleState();

    g.setColour (acceso ? colore.withAlpha (0.16f) : fondoTerminale);
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (acceso ? colore.withAlpha (0.75f) : colori::linea.brighter (sopra ? 0.4f : 0.1f));
    g.drawRoundedRectangle (r, 2.0f, 1.0f);

    g.setColour (acceso ? colore : colori::secondario.withAlpha (sopra ? 0.9f : 0.55f));
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.5f, juce::Font::plain));
    g.drawText ((acceso ? "+" : "-") + getButtonText(), getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e),
      mono (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain)),
      gufo (juce::ImageCache::getFromMemory (RisorseMonitor::gufo_png, RisorseMonitor::gufo_pngSize)),
      numeri { { id::notaMin, "NOTA DA" }, { id::notaMax, "NOTA A" }, { id::numeroCc, "CC N." } }
{
    setLookAndFeel (&stile);

    std::tuple<const char*, const char*, Tipo> elenco[] = {
        { id::note, "NOTE", Tipo::notaOn }, { id::cc, "CC", Tipo::cc }, { id::pitchBend, "PITCH", Tipo::pitchBend },
        { id::aftertouch, "AFTERT", Tipo::aftertouch }, { id::programma, "PROGRAM", Tipo::programma },
        { id::sysex, "SYSEX", Tipo::sysex }, { id::sistema, "START/STOP", Tipo::start }, { id::clock, "CLOCK", Tipo::clock },
        { id::sensing, "SENSING", Tipo::sensing } };

    for (auto& [idFiltro, testo, tipo] : elenco)
    {
        Filtro f { idFiltro, std::make_unique<Interruttore> (testo, colore (tipo) == colori::secondario ? colori::testo : colore (tipo)), nullptr };
        addAndMakeVisible (*f.pulsante);
        f.attacco = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, idFiltro, *f.pulsante);
        filtri.push_back (std::move (f));
    }

    canale.addItem ("tutti", 1);
    for (int c = 1; c <= 16; ++c)
        canale.addItem (juce::String (c), c + 1);
    addAndMakeVisible (canale);
    attaccoCanale = std::make_unique<Attacco::ComboBoxAttachment> (elab.parametri, id::canale, canale);

    for (auto& n : numeri)
    {
        n.slider.setSliderStyle (juce::Slider::LinearBar);
        n.slider.setColour (juce::Slider::trackColourId, colori::accento.withAlpha (0.22f));
        n.slider.setColour (juce::Slider::backgroundColourId, fondoTerminale);
        n.slider.setColour (juce::Slider::textBoxTextColourId, colori::chiaro);
        n.slider.setColour (juce::Slider::textBoxOutlineColourId, colori::linea);
        addAndMakeVisible (n.slider);
        n.attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, n.id, n.slider);
        if (auto* p = elab.parametri.getParameter (n.id))
            n.slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }

    addAndMakeVisible (pausa);
    attaccoPausa = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, id::pausa, pausa);

    addAndMakeVisible (cancella);
    cancella.onClick = [this] { elab.cancella(); indietro = 0; ultimoTotale = -1; avviso.clear(); repaint(); };
    addAndMakeVisible (salva);
    salva.onClick = [this] { menuSalva(); };

    setSize (larghezzaFinestra, altezzaFinestra);
    startTimerHz (30);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::menuSalva()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Salva in Documenti\\Essenza\\Log MIDI"_u);
    m.addItem (1, "Testo (.txt)");
    m.addItem (2, "CSV (.csv)");
    m.addItem (3, "JSON (.json)");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (salva), [this] (int scelta)
    {
        if (scelta <= 0)
            return;

        const char* formati[] = { "txt", "csv", "json" };
        auto file = elab.salva (formati[scelta - 1]);
        avviso = file == juce::File() ? "errore: il file non si scrive" : "salvato " + file.getFileName();
        finoA = juce::Time::getMillisecondCounterHiRes() + 6000.0;
        repaint (areaStato);
    });
}

void Vista::timerCallback()
{
    if (++battiti % 16 == 0)
    {
        cursoreAcceso = ! cursoreAcceso;
        repaint (areaStato);
    }

    if (avviso.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() > finoA)
    {
        avviso.clear();
        repaint (areaStato);
    }

    if (elab.totale() != ultimoTotale)
    {
        if (indietro > 0 && ultimoTotale >= 0)
            indietro += (int) (elab.totale() - ultimoTotale);   // chi sta leggendo indietro non si vede scorrere la pagina
        ultimoTotale = elab.totale();
        repaint (areaTerminale);
        repaint (areaContatori);
    }
}

void Vista::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& rotella)
{
    if (! areaTerminale.contains (e.getPosition()))
        return;

    auto passi = juce::roundToInt (rotella.deltaY * 12.0f);
    if (passi == 0)
        passi = rotella.deltaY > 0 ? 1 : -1;

    indietro = juce::jlimit (0, juce::jmax (0, (int) elab.storia().size() - 1), indietro + passi);
    repaint (areaTerminale);
}

//==============================================================================
void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    disegnaTitolo (g, "Monitor MIDI");

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::plain));
    for (auto& [area, testo] : etichette)
        g.drawText (testo, area, juce::Justification::centredLeft);

    disegnaTerminale (g, areaTerminale);
    disegnaContatori (g, areaContatori);

    // La riga di comando.
    auto r = areaStato;
    g.setColour (fondoTerminale);
    g.fillRect (r);
    g.setColour (colori::linea);
    g.drawRect (r);

    r.reduce (10, 0);
    g.setFont (mono);
    juce::String prompt = elab.inPausa() ? "essenza:midi$ pausa" : "essenza:midi$ ascolto";
    g.setColour (elab.inPausa() ? colori::rosso : fosforo);
    g.drawText (prompt, r, juce::Justification::centredLeft);

    auto larghezzaPrompt = juce::GlyphArrangement::getStringWidthInt (mono, prompt + " ");
    if (cursoreAcceso)
        g.fillRect (r.getX() + larghezzaPrompt, r.getCentreY() - 7, 8, 14);

    juce::String destra;
    if (avviso.isNotEmpty())
        destra = avviso;
    else
        destra = elab.fileCorrente().getFileName() + (elab.persi() > 0 ? "   persi " + juce::String (elab.persi()) : "");

    g.setColour (avviso.isNotEmpty() ? colori::accento : colori::secondario);
    g.drawText (destra, r, juce::Justification::centredRight);
}

void Vista::disegnaTerminale (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (fondoTerminale);
    g.fillRect (area);

    // Griglia sottile e scanline: un terminale, non uno schermo di misura.
    g.setColour (fosforo.withAlpha (0.025f));
    for (int x = area.getX() + 40; x < area.getRight(); x += 40)
        g.drawVerticalLine (x, (float) area.getY(), (float) area.getBottom());
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    for (int y = area.getY(); y < area.getBottom(); y += 3)
        g.drawHorizontalLine (y, (float) area.getX(), (float) area.getRight());

    // Il gufo piccolo, in basso a destra.
    if (gufo.isValid())
    {
        auto lato = 64.0f;
        g.setOpacity (0.10f);
        g.drawImage (gufo, juce::Rectangle<float> (lato * gufo.getWidth() / gufo.getHeight(), lato)
                               .withPosition ((float) area.getRight() - 14.0f - lato * gufo.getWidth() / gufo.getHeight(),
                                              (float) area.getBottom() - 12.0f - lato),
                     juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    g.setColour (colori::linea);
    g.drawRect (area);

    auto interno = area.reduced (10, 6);
    g.setFont (mono);
    auto larghezzaCarattere = juce::GlyphArrangement::getStringWidth (mono, "0");

    // Disegna i testi dalla colonna 'prima' in poi; l'ultima colonna arriva fino al bordo.
    auto disegnaColonne = [&] (juce::Rectangle<int> riga, const juce::StringArray& testi, int prima)
    {
        auto x = (float) riga.getX();
        for (int k = 0; k < prima; ++k)
            x += (float) colonne[k].caratteri * larghezzaCarattere;

        for (int i = 0; i < testi.size(); ++i)
        {
            auto w = (float) colonne[prima + i].caratteri * larghezzaCarattere;
            auto ultima = prima + i == (int) std::size (colonne) - 1;
            g.drawText (testi[i], juce::Rectangle<float> (x, (float) riga.getY(), ultima ? (float) riga.getRight() - x : w,
                                                          (float) riga.getHeight()),
                        juce::Justification::centredLeft, false);
            x += w;
        }
    };

    // Intestazione.
    auto testa = interno.removeFromTop (altezzaRiga);
    g.setColour (colori::secondario);
    juce::StringArray titoli;
    for (auto& c : colonne)
        titoli.add (c.titolo);
    disegnaColonne (testa, titoli, 0);
    g.setColour (colori::linea);
    g.drawHorizontalLine (interno.getY() + 1, (float) interno.getX(), (float) interno.getRight());
    interno.removeFromTop (5);

    auto& storia = elab.storia();
    auto righeVisibili = interno.getHeight() / altezzaRiga;

    if (storia.empty())
    {
        g.setColour (colori::secondario.withAlpha (0.6f));
        g.drawText ("// in attesa di MIDI sulla traccia", interno.removeFromTop (altezzaRiga), juce::Justification::centredLeft);
        return;
    }

    // Le più nuove in basso; con la rotella si torna indietro.
    auto ultimo = (int) storia.size() - 1 - indietro;
    auto y = interno.getY() + (righeVisibili - 1) * altezzaRiga;

    for (int i = ultimo; i >= 0 && y >= interno.getY(); --i, y -= altezzaRiga)
    {
        const auto& e = storia[(size_t) i];
        auto t = tipoDi (e);
        auto c = canaleDi (e);
        auto riga = juce::Rectangle<int> (interno.getX(), y, interno.getWidth(), altezzaRiga);

        if (i == (int) storia.size() - 1)
        {
            g.setColour (colore (t).withAlpha (0.08f));
            g.fillRect (riga.expanded (4, 0));
        }

        auto bb = battutaBattito (e);
        juce::StringArray testi { ora (e), e.haTempo ? numero (e.secondi, 3) : "-", bb.isEmpty() ? "-" : bb,
                                  c > 0 ? juce::String (c).paddedLeft ('0', 2) : "--", sigla (t), esadecimale (e), valore (e) };

        // Il tempo in grigio, il resto nel colore del tipo: si legge la colonna dei tipi a colpo d'occhio.
        g.setColour (colori::secondario.withAlpha (0.75f));
        disegnaColonne (riga, { testi[0], testi[1], testi[2] }, 0);

        g.setColour (colore (t));
        disegnaColonne (riga, { testi[3], testi[4], testi[5], testi[6] }, 3);
    }

    if (indietro > 0)
    {
        auto nota = juce::String ("[ ") + juce::String (indietro) + " righe indietro ]";
        g.setColour (colori::accento);
        g.drawText (nota, area.reduced (12, 6).removeFromTop (altezzaRiga), juce::Justification::centredRight);
    }
}

void Vista::disegnaContatori (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (fondoTerminale);
    g.fillRect (area);
    g.setColour (colori::linea);
    g.drawRect (area);

    auto r = area.reduced (10, 8);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
    g.setColour (colori::secondario);
    g.drawText ("CONTATORI", r.removeFromTop (altezzaRiga), juce::Justification::centredLeft);
    r.removeFromTop (4);

    int massimo = 1;
    for (auto t : tipiContati)
        massimo = juce::jmax (massimo, elab.conteggio (t));

    for (auto t : tipiContati)
    {
        auto riga = r.removeFromTop (altezzaRiga + 3);
        auto n = elab.conteggio (t);

        g.setColour (n > 0 ? colore (t) : colori::secondario.withAlpha (0.35f));
        g.drawText (sigla (t), riga.withTrimmedBottom (3), juce::Justification::centredLeft);
        g.drawText (juce::String (n), riga.withTrimmedBottom (3), juce::Justification::centredRight);

        auto barra = riga.removeFromBottom (2).toFloat();
        g.setColour (colori::linea);
        g.fillRect (barra);
        g.setColour (colore (t).withAlpha (0.7f));
        g.fillRect (barra.withWidth (barra.getWidth() * (float) n / (float) massimo));
    }

    // Densità: i messaggi dell'ultimo secondo.
    auto adesso = (double) juce::Time::currentTimeMillis();
    int ultimoSecondo = 0;
    auto& storia = elab.storia();
    for (auto i = storia.rbegin(); i != storia.rend() && i->ora > adesso - 1000.0; ++i)
        ++ultimoSecondo;

    r.removeFromTop (8);
    g.setColour (colori::secondario);
    g.drawText ("TOTALE", r.removeFromTop (altezzaRiga), juce::Justification::centredLeft);
    g.setColour (colori::chiaro);
    g.drawText (juce::String (elab.totale()), r.withHeight (altezzaRiga).translated (0, -altezzaRiga), juce::Justification::centredRight);
    g.setColour (colori::secondario);
    g.drawText ("MSG/S", r.removeFromTop (altezzaRiga), juce::Justification::centredLeft);
    g.setColour (fosforo);
    g.drawText (juce::String (ultimoSecondo), r.withHeight (altezzaRiga).translated (0, -altezzaRiga), juce::Justification::centredRight);
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    auto testa = r.removeFromTop (50).withTrimmedTop (14).withTrimmedBottom (10);
    salva.setBounds (testa.removeFromRight (76));
    testa.removeFromRight (6);
    cancella.setBounds (testa.removeFromRight (84));
    testa.removeFromRight (6);
    pausa.setBounds (testa.removeFromRight (78));

    // I filtri: i tipi su una riga, canale e intervalli sotto.
    areaFiltri = r.removeFromTop (58);
    auto prima = areaFiltri.removeFromTop (24);
    auto larghezza = prima.getWidth() / (int) filtri.size();
    for (auto& f : filtri)
        f.pulsante->setBounds (prima.removeFromLeft (larghezza).reduced (2, 0));

    auto seconda = areaFiltri.withTrimmedTop (8).removeFromTop (22);
    etichette.add ({ seconda.removeFromLeft (58), "CANALE" });
    canale.setBounds (seconda.removeFromLeft (80));
    seconda.removeFromLeft (16);

    for (auto& n : numeri)
    {
        etichette.add ({ seconda.removeFromLeft (n.nome.length() * 7 + 10), n.nome });
        n.slider.setBounds (seconda.removeFromLeft (84));
        seconda.removeFromLeft (16);
    }

    r.removeFromBottom (12);
    areaStato = r.removeFromBottom (26);
    r.removeFromBottom (6);
    areaContatori = r.removeFromRight (176);
    r.removeFromRight (6);
    areaTerminale = r;
}
