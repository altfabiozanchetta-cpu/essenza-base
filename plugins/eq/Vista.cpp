#include "Vista.h"
#include "BinaryData.h"

using namespace eq;

namespace
{
    constexpr int larghezzaFinestra = 710, altezzaFinestra = 466;
    constexpr double fMinima = 20.0, fMassima = 20000.0, dbScala = 20.0;
}

//==============================================================================
Curva::Curva (Elaborazione& e) : elab (e)
{
    gufo = juce::ImageCache::getFromMemory (RisorseEq::gufo_png, RisorseEq::gufo_pngSize);
}

juce::Rectangle<float> Curva::areaGrafico() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (30.0f).withTrimmedBottom (16.0f).reduced (4.0f, 8.0f);
}

float Curva::xDaFrequenza (double f) const
{
    auto a = areaGrafico();
    return a.getX() + a.getWidth() * (float) (std::log (f / fMinima) / std::log (fMassima / fMinima));
}

double Curva::frequenzaDaX (float x) const
{
    auto a = areaGrafico();
    auto p = juce::jlimit (0.0, 1.0, (double) ((x - a.getX()) / a.getWidth()));
    return fMinima * std::pow (fMassima / fMinima, p);
}

float Curva::yDaDecibel (double db) const
{
    auto a = areaGrafico();
    return a.getCentreY() - (float) (db / dbScala) * a.getHeight() * 0.5f;
}

double Curva::decibelDaY (float y) const
{
    auto a = areaGrafico();
    return (a.getCentreY() - y) / (a.getHeight() * 0.5f) * dbScala;
}

juce::Point<float> Curva::punto (int b) const
{
    // I tagli non hanno guadagno: il loro punto sta sullo zero.
    auto f = elab.valore (id::frequenza (b));
    auto taglio = elab.forma (b) == Forma::passaAlto || elab.forma (b) == Forma::passaBasso;
    return { xDaFrequenza (f), yDaDecibel (taglio ? 0.0 : elab.valore (id::guadagno (b))) };
}

int Curva::bandaVicina (juce::Point<float> p) const
{
    int migliore = -1;
    auto distanza = 12.0f;
    for (int b = 0; b < numeroBande; ++b)
        if (auto d = punto (b).getDistanceFrom (p); d < distanza)
            distanza = d, migliore = b;
    return migliore;
}

void Curva::paint (juce::Graphics& g)
{
    auto a = areaGrafico();
    g.setColour (colori::superficie.darker (0.25f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

    // Il gufo in filigrana, al centro.
    if (gufo.isValid())
    {
        auto lato = a.getHeight() * 0.9f;
        g.setOpacity (0.08f);
        g.drawImage (gufo, juce::Rectangle<float> (lato * gufo.getWidth() / gufo.getHeight(), lato).withCentre (a.getCentre()),
                     juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    // Griglia: decadi e mezze decadi, e i dB ogni 6.
    g.setFont (juce::FontOptions (10.0f));
    const double linee[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    const char* nomi[]   = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
    for (int i = 0; i < (int) std::size (linee); ++i)
    {
        auto x = xDaFrequenza (linee[i]);
        g.setColour (colori::linea);
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (colori::secondario);
        g.drawText (nomi[i], juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ x, a.getBottom() + 12.0f }), juce::Justification::centred);
    }
    for (int db = -18; db <= 18; db += 6)
    {
        auto y = yDaDecibel (db);
        g.setColour (db == 0 ? colori::linea.brighter (0.4f) : colori::linea);
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (colori::secondario);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (4.0f, y - 7.0f, 24.0f, 14.0f), juce::Justification::centredRight);
    }

    // La risposta: somma in dB delle bande attive.
    auto fc = elab.frequenzaCampionamento();
    Coefficienti c[numeroBande];
    for (int b = 0; b < numeroBande; ++b)
        c[b] = elab.coefficienti (b, fc);

    juce::Path curva, banda;
    for (auto x = a.getX(); x <= a.getRight(); x += 1.0f)
    {
        auto f = frequenzaDaX (x);
        double totale = 0.0;
        for (auto& k : c)
            totale += k.decibelA (f, fc);

        auto y = juce::jlimit (a.getY() - 2.0f, a.getBottom() + 2.0f, yDaDecibel (totale));
        if (x == a.getX()) curva.startNewSubPath (x, y); else curva.lineTo (x, y);

        if (selezionata >= 0)
        {
            auto ys = juce::jlimit (a.getY(), a.getBottom(), yDaDecibel (c[selezionata].decibelA (f, fc)));
            if (x == a.getX()) banda.startNewSubPath (x, ys); else banda.lineTo (x, ys);
        }
    }

    g.saveState();
    g.reduceClipRegion (a.toNearestInt());
    auto riempimento = curva;
    riempimento.lineTo (a.getRight(), yDaDecibel (0.0));
    riempimento.lineTo (a.getX(), yDaDecibel (0.0));
    riempimento.closeSubPath();
    g.setColour (colori::accento.withAlpha (0.10f));
    g.fillPath (riempimento);

    if (selezionata >= 0)
    {
        g.setColour (colori::chiaro.withAlpha (0.35f));
        g.strokePath (banda, juce::PathStrokeType (1.0f));
    }
    g.setColour (colori::accento);
    g.strokePath (curva, juce::PathStrokeType (2.0f));
    g.restoreState();

    // I punti, con il numero della banda.
    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    for (int b = 0; b < numeroBande; ++b)
    {
        auto p = punto (b);
        auto attiva = elab.valore (id::attiva (b)) > 0.5f;
        auto evidente = b == selezionata || b == sopra;
        auto cerchio = juce::Rectangle<float> (16.0f, 16.0f).withCentre (p);

        if (attiva)
        {
            g.setColour (evidente ? colori::chiaro : colori::accento);
            g.fillEllipse (cerchio);
            g.setColour (colori::fondo);
        }
        else
        {
            g.setColour (colori::fondo.withAlpha (0.8f));
            g.fillEllipse (cerchio);
            g.setColour (evidente ? colori::testo : colori::secondario);
            g.drawEllipse (cerchio.reduced (0.75f), 1.5f);
        }
        g.drawText (juce::String (b + 1), cerchio, juce::Justification::centred);
    }
}

void Curva::imposta (const juce::String& identificativo, float valoreReale)
{
    if (auto* p = elab.parametri.getParameter (identificativo))
        p->setValueNotifyingHost (p->convertTo0to1 (valoreReale));
}

void Curva::seleziona (int banda)
{
    if (banda == selezionata)
        return;
    selezionata = banda;
    repaint();
    if (onSelezione)
        onSelezione();
}

void Curva::mouseMove (const juce::MouseEvent& e)
{
    auto b = bandaVicina (e.position);
    if (b != sopra)
    {
        sopra = b;
        setMouseCursor (b >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void Curva::mouseExit (const juce::MouseEvent&)
{
    sopra = -1;
    repaint();
}

void Curva::mouseDown (const juce::MouseEvent& e)
{
    trascinata = bandaVicina (e.position);
    seleziona (trascinata);
    if (trascinata < 0)
        return;

    for (auto& p : { id::frequenza (trascinata), id::guadagno (trascinata) })
        if (auto* parametro = elab.parametri.getParameter (p))
            parametro->beginChangeGesture();
}

void Curva::mouseDrag (const juce::MouseEvent& e)
{
    if (trascinata < 0)
        return;

    imposta (id::frequenza (trascinata), (float) frequenzaDaX (e.position.x));

    auto taglio = elab.forma (trascinata) == Forma::passaAlto || elab.forma (trascinata) == Forma::passaBasso;
    if (! taglio)
        imposta (id::guadagno (trascinata), (float) juce::jlimit (-(double) guadagnoMassimo, (double) guadagnoMassimo, decibelDaY (e.position.y)));
}

void Curva::mouseUp (const juce::MouseEvent&)
{
    if (trascinata < 0)
        return;

    for (auto& p : { id::frequenza (trascinata), id::guadagno (trascinata) })
        if (auto* parametro = elab.parametri.getParameter (p))
            parametro->endChangeGesture();
    trascinata = -1;
}

void Curva::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (auto b = bandaVicina (e.position); b >= 0)
        imposta (id::guadagno (b), 0.0f);
}

void Curva::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& rotella)
{
    auto b = bandaVicina (e.position);
    if (b < 0)
        b = selezionata;
    if (b < 0)
        return;

    auto q = elab.valore (id::q (b)) * std::pow (1.15f, rotella.deltaY * 4.0f);
    imposta (id::q (b), juce::jlimit (0.3f, 10.0f, q));
}

//==============================================================================
Vista::Vista (Elaborazione& e)
    : AudioProcessorEditor (e), elab (e), curva (e),
      barra (e.preset, Elaborazione::presetFabbrica(), [&e] (int i) { e.applicaFabbrica (i); })
{
    setLookAndFeel (&stile);

    addAndMakeVisible (curva);
    addAndMakeVisible (barra);
    curva.onSelezione = [this] { repaint(); };

    for (int b = 0; b < numeroBande; ++b)
    {
        auto& c = colonne[b];
        c.attiva.setButtonText (juce::String (b + 1));
        c.attiva.setClickingTogglesState (true);
        c.attiva.setTooltip ("Accende o spegne la banda");
        addAndMakeVisible (c.attiva);
        c.aAttiva = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, id::attiva (b), c.attiva);

        if (b == 0 || b == numeroBande - 1)
        {
            c.forma.addItemList (sceltaForma(), 1);
            addAndMakeVisible (c.forma);
            c.aForma = std::make_unique<Attacco::ComboBoxAttachment> (elab.parametri, id::forma (b), c.forma);
        }

        manopola (c.frequenza, id::frequenza (b), c.aFrequenza, frequenzaIniziale[b]);
        manopola (c.guadagno, id::guadagno (b), c.aGuadagno, 0.0);
        manopola (c.q, id::q (b), c.aQ, qIniziale);
    }

    manopola (ingresso, id::ingresso, aIngresso, 0.0);
    manopola (uscita, id::uscita, aUscita, 0.0);

    setSize (larghezzaFinestra, altezzaFinestra);
    startTimerHz (30);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::manopola (juce::Slider& s, const juce::String& identificativo, std::unique_ptr<Attacco::SliderAttachment>& attacco, double perDoppioClic)
{
    essenza::preparaManopola (s);
    addAndMakeVisible (s);
    attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, identificativo, s);
    s.setDoubleClickReturnValue (true, perDoppioClic);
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
        curva.repaint();

        // Il guadagno non conta per i tagli.
        for (int b : { 0, numeroBande - 1 })
        {
            auto forma = elab.forma (b);
            colonne[b].guadagno.setEnabled (forma != Forma::passaAlto && forma != Forma::passaBasso);
        }
    }
}

void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    essenza::disegnaTitolo (g, "Equalizzatore");

    if (juce::isPositiveAndBelow (curva.selezionata, numeroBande))
    {
        g.setColour (colori::superficie.withAlpha (0.7f));
        g.fillRoundedRectangle (areaColonne[curva.selezionata].toFloat(), 4.0f);
    }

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

    curva.setBounds (r.removeFromTop (178));
    r.removeFromTop (10);
    r.removeFromBottom (12);

    // A destra ingresso e uscita, una sopra l'altra.
    auto destra = r.removeFromRight (90);
    auto meta = destra.getHeight() / 2;
    for (auto [s, nome] : { std::pair { &ingresso, "Ingresso" }, std::pair { &uscita, "Uscita" } })
    {
        auto cella = destra.removeFromTop (meta).reduced (0, 2);
        etichette.add ({ cella.removeFromTop (14), nome });
        s->setBounds (cella);
    }
    r.removeFromRight (8);

    // A sinistra i nomi delle righe; poi una colonna per banda.
    const int altezzaTesta = 24, altezzaRiga = 64;
    auto nomiRighe = r.removeFromLeft (40);
    nomiRighe.removeFromTop (altezzaTesta + 4);
    for (auto* nome : { "Freq", "Guad.", "Q" })
        etichette.add ({ nomiRighe.removeFromTop (altezzaRiga).withTrimmedBottom (16), nome });

    auto larghezza = r.getWidth() / numeroBande;
    for (int b = 0; b < numeroBande; ++b)
    {
        auto& c = colonne[b];
        auto colonna = r.removeFromLeft (larghezza);
        areaColonne[b] = colonna.withHeight (altezzaTesta + 4 + 3 * altezzaRiga + 4).reduced (2, 0);

        auto testaColonna = colonna.removeFromTop (altezzaTesta).reduced (3, 0);
        c.attiva.setBounds (testaColonna.removeFromLeft (22));
        testaColonna.removeFromLeft (3);
        if (b == 0 || b == numeroBande - 1)
            c.forma.setBounds (testaColonna);
        else
            etichette.add ({ testaColonna, "Campana" });

        colonna.removeFromTop (4);
        for (auto* s : { &c.frequenza, &c.guadagno, &c.q })
            s->setBounds (colonna.removeFromTop (altezzaRiga).reduced (6, 0));
    }
}
