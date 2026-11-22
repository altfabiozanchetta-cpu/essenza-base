#include "Disegno.h"
#include "BinaryData.h"

using namespace spettro;

//==============================================================================
StileSpettro::StileSpettro()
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

void StileSpettro::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float inizio, float fine, juce::Slider&)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto raggio = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 3.0f;
    auto centro = area.getCentre();
    auto angolo = inizio + pos * (fine - inizio);
    juce::PathStrokeType tratto (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path traccia;
    traccia.addCentredArc (centro.x, centro.y, raggio, raggio, 0.0f, inizio, fine, true);
    g.setColour (colori::linea.brighter (0.15f));
    g.strokePath (traccia, tratto);

    juce::Path valore;
    valore.addCentredArc (centro.x, centro.y, raggio, raggio, 0.0f, inizio, angolo, true);
    g.setColour (colori::accento);
    g.strokePath (valore, tratto);

    auto corpo = raggio - 6.0f;
    g.setGradientFill (juce::ColourGradient (colori::superficie.brighter (0.25f), centro.x, centro.y - corpo,
                                             colori::superficie.darker (0.2f), centro.x, centro.y + corpo, false));
    g.fillEllipse (juce::Rectangle<float> (corpo * 2.0f, corpo * 2.0f).withCentre (centro));

    auto punta = centro.getPointOnCircumference (corpo - 3.0f, angolo);
    auto base  = centro.getPointOnCircumference (corpo * 0.3f, angolo);
    g.setColour (colori::chiaro);
    g.drawLine ({ base, punta }, 2.0f);
}

void StileSpettro::drawLabel (juce::Graphics& g, juce::Label& l)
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

void StileSpettro::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool sopra, bool premuto)
{
    auto colore = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : colori::superficie;
    if (premuto)     colore = colore.brighter (0.15f);
    else if (sopra)  colore = colore.brighter (0.07f);

    g.setColour (colore);
    g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (0.5f), 3.0f);
}

void StileSpettro::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    auto area = juce::Rectangle<float> ((float) w, (float) h).reduced (0.5f);
    g.setColour (c.isMouseOver (true) ? colori::superficie.brighter (0.07f) : colori::superficie);
    g.fillRoundedRectangle (area, 3.0f);

    juce::Path freccia;
    auto cx = (float) w - 12.0f, cy = (float) h * 0.5f;
    freccia.startNewSubPath (cx - 4.0f, cy - 2.0f);
    freccia.lineTo (cx, cy + 2.0f);
    freccia.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (colori::secondario);
    g.strokePath (freccia, juce::PathStrokeType (1.5f));
}

//==============================================================================
Spettro::Spettro (Elaborazione& e) : elab (e)
{
    gufo = juce::ImageCache::getFromMemory (RisorseSpettro::gufo_png, RisorseSpettro::gufo_pngSize);

    for (int c = 0; c < 2; ++c)
        for (int b = 0; b < numeroBande; ++b)
            livello[c][b] = picco[c][b] = -120.0f;

    schema = spettro::schema (0);
}

void Spettro::aggiorna (float secondi)
{
    dinamica = valoriDinamica[juce::jlimit (0, 4, (int) elab.valore (id::dinamica))];
    canali = elab.valore (id::canali) < 0.5f ? 1 : 2;
    schema = spettro::schema ((int) elab.valore (id::colori));

    auto indicePicco = juce::jlimit (0, 5, (int) elab.valore (id::picco));
    auto tenuta = valoriPicco[indicePicco];
    mostraPicco = indicePicco != 0;

    auto sensibilita = elab.valore (id::sensibilita);
    auto discesa = elab.valore (id::decadimento) * secondi;

    for (int c = 0; c < 2; ++c)
    {
        for (int b = 0; b < numeroBande; ++b)
        {
            auto lineare = Elaborazione::leggi (elab.bande[c][b]);
            if (c >= canali)
                continue;

            // +3 dB: un seno a fondo scala segna 0, come sui misuratori di picco.
            auto db = lineare > 0.0f ? juce::Decibels::gainToDecibels (lineare) + 3.01f + sensibilita : -120.0f;

            auto& l = livello[c][b];
            l = juce::jmax (db, l - discesa, -120.0f);
            massimo = juce::jmax (massimo, db);

            auto& p = picco[c][b];
            auto& eta = etaPicco[c][b];

            if (l >= p)
            {
                p = l;
                eta = 0.0f;
            }
            else
            {
                eta += secondi;
                if (tenuta >= 0.0f && eta > tenuta)
                    p = juce::jmax (l, p - discesa);
            }
        }
    }

    repaint();
}

void Spettro::mouseDown (const juce::MouseEvent&)
{
    for (int c = 0; c < 2; ++c)
        for (int b = 0; b < numeroBande; ++b)
        {
            picco[c][b] = livello[c][b];
            etaPicco[c][b] = 0.0f;
        }

    massimo = -120.0f;
    repaint();
}

float Spettro::normale (float db) const
{
    return juce::jlimit (0.0f, 1.0f, (db + dinamica) / dinamica);
}

juce::Rectangle<float> Spettro::areaGrafico() const
{
    auto r = getLocalBounds().toFloat().reduced (10.0f);
    r.removeFromLeft (28.0f);
    r.removeFromBottom (18.0f);
    r.removeFromTop (8.0f);
    return r;
}

void Spettro::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colori::superficie);
    g.fillRoundedRectangle (r, 6.0f);

    auto area = areaGrafico();
    auto modo = (int) elab.valore (id::modo);

    // Il gufo sullo sfondo, come nella timeline di Essenza.
    if (elab.valore (id::gufo) > 0.5f && gufo.isValid())
    {
        auto h = area.getHeight() * 0.9f;
        auto w = h * (float) gufo.getWidth() / (float) gufo.getHeight();
        g.setOpacity (0.08f);
        g.drawImage (gufo, juce::Rectangle<float> (w, h).withCentre (area.getCentre()), juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }

    disegnaGriglia (g, area, dinamica, modo == 3);

    {
        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (area.expanded (0.0f, 1.0f).toNearestInt());

        switch (modo)
        {
            case 1:  disegnaBarre (g, area, true); break;
            case 2:  disegnaCurva (g, area); break;
            case 3:  disegnaSpecchio (g, area); break;
            default: disegnaBarre (g, area, false); break;
        }
    }

    // Frequenze sotto il grafico.
    auto larghezza = area.getWidth() / (float) numeroBande;
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (colori::secondario);
    for (int b = 0; b < numeroBande; ++b)
        g.drawText (etichette[b], juce::Rectangle<float> (area.getX() + (float) b * larghezza, area.getBottom() + 3.0f, larghezza, 14.0f),
                    juce::Justification::centred);

    // Canali e massimo raggiunto.
    g.setFont (juce::FontOptions (11.0f));
    auto testa = area.reduced (6.0f, 4.0f).removeFromTop (14.0f);

    if (canali == 2)
    {
        auto destro = modo == 2 ? schema.alto : schema.medio;
        if (modo == 3)
        {
            g.setColour (schema.medio);
            g.drawText ("L", testa, juce::Justification::centredLeft);
            g.drawText ("R", area.reduced (6.0f, 4.0f).removeFromBottom (14.0f), juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (schema.medio);
            g.drawText ("L", testa.withWidth (12.0f), juce::Justification::centredLeft);
            g.setColour (destro);
            g.drawText ("R", testa.withX (testa.getX() + 12.0f).withWidth (12.0f), juce::Justification::centredLeft);
        }
    }
    else
    {
        g.setColour (colori::secondario);
        g.drawText ("MONO", testa, juce::Justification::centredLeft);
    }

    if (massimo > -120.0f)
    {
        g.setColour (massimo >= 0.0f ? colori::rosso : colori::secondario);
        g.drawText ("MAX  " + decibel (massimo), testa, juce::Justification::centredRight);
    }
}

void Spettro::disegnaGriglia (juce::Graphics& g, juce::Rectangle<float> area, float gamma, bool specchio)
{
    auto passo = gamma <= 48.0f ? 6.0f : 12.0f;
    g.setFont (juce::FontOptions (10.0f));

    for (float db = 0.0f; db >= -gamma + 0.1f; db -= passo)
    {
        auto v = normale (db);
        juce::Array<float> righe;

        if (specchio)
        {
            auto meta = area.getHeight() * 0.5f;
            righe.add (area.getCentreY() - v * meta);
            righe.add (area.getCentreY() + v * meta);
        }
        else
        {
            righe.add (area.getBottom() - v * area.getHeight());
        }

        for (auto y : righe)
        {
            g.setColour (colori::linea.brighter (db == 0.0f ? 0.25f : 0.05f));
            g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
            g.setColour (colori::secondario.withAlpha (0.8f));
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (area.getX() - 34.0f, y - 7.0f, 28.0f, 14.0f),
                        juce::Justification::centredRight);
        }
    }

    g.setColour (colori::linea.brighter (0.05f));
    if (specchio)
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());
    else
        g.drawHorizontalLine ((int) area.getBottom(), area.getX(), area.getRight());
}

void Spettro::disegnaBarre (juce::Graphics& g, juce::Rectangle<float> area, bool led)
{
    juce::ColourGradient gradiente (schema.basso, area.getBottomLeft(), schema.alto, area.getTopLeft(), false);
    gradiente.addColour (schema.puntoMedio, schema.medio);

    auto larghezza = area.getWidth() / (float) numeroBande;
    auto altezza = area.getHeight();
    constexpr int segmenti = 30;
    auto hs = altezza / (float) segmenti;

    for (int b = 0; b < numeroBande; ++b)
    {
        auto centro = area.getX() + ((float) b + 0.5f) * larghezza;

        for (int c = 0; c < canali; ++c)
        {
            float x, w;
            if (canali == 1) { w = larghezza * 0.62f; x = centro - w * 0.5f; }
            else             { w = larghezza * 0.30f; x = c == 0 ? centro - w - larghezza * 0.02f : centro + larghezza * 0.02f; }

            auto v = normale (livello[c][b]);
            auto vp = normale (picco[c][b]);

            if (led)
            {
                auto accesi = (int) std::round (v * (float) segmenti);
                for (int s = 0; s < segmenti; ++s)
                {
                    auto y = area.getBottom() - (float) (s + 1) * hs;
                    g.setColour (s < accesi ? gradiente.getColourAtPosition (((float) s + 0.5f) / (float) segmenti)
                                            : colori::linea.withAlpha (0.55f));
                    g.fillRect (x, y + 1.0f, w, hs - 2.0f);
                }

                if (mostraPicco && vp > 0.0f)
                {
                    auto s = juce::jmin (segmenti - 1, (int) (vp * (float) segmenti));
                    g.setColour (schema.picco);
                    g.fillRect (x, area.getBottom() - (float) (s + 1) * hs + 1.0f, w, hs - 2.0f);
                }
            }
            else
            {
                g.setGradientFill (gradiente);
                g.fillRect (x, area.getBottom() - v * altezza, w, v * altezza);

                if (mostraPicco && vp > 0.0f)
                {
                    g.setColour (schema.picco);
                    g.fillRect (x, area.getBottom() - vp * altezza - 1.0f, w, 2.0f);
                }
            }
        }
    }
}

void Spettro::disegnaCurva (juce::Graphics& g, juce::Rectangle<float> area)
{
    auto larghezza = area.getWidth() / (float) numeroBande;

    for (int c = 0; c < canali; ++c)
    {
        // Punti al centro di ogni banda, più i due bordi; tra un punto e l'altro una Catmull-Rom.
        juce::Array<juce::Point<float>> p;
        auto y = [&] (int b) { return area.getBottom() - normale (livello[c][b]) * area.getHeight(); };

        p.add ({ area.getX(), y (0) });
        for (int b = 0; b < numeroBande; ++b)
            p.add ({ area.getX() + ((float) b + 0.5f) * larghezza, y (b) });
        p.add ({ area.getRight(), y (numeroBande - 1) });

        juce::Path curva;
        curva.startNewSubPath (p[0]);
        for (int i = 0; i + 1 < p.size(); ++i)
        {
            auto p0 = p[juce::jmax (0, i - 1)], p1 = p[i], p2 = p[i + 1], p3 = p[juce::jmin (p.size() - 1, i + 2)];
            curva.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
        }

        auto colore = (c == 0) ? schema.medio : schema.alto;

        juce::Path pieno (curva);
        pieno.lineTo (area.getBottomRight());
        pieno.lineTo (area.getBottomLeft());
        pieno.closeSubPath();

        juce::ColourGradient gradiente (schema.basso.withAlpha (0.15f), area.getBottomLeft(),
                                        colore.withAlpha (canali == 2 ? 0.25f : 0.4f), area.getTopLeft(), false);
        g.setGradientFill (gradiente);
        g.fillPath (pieno);

        g.setColour (colore);
        g.strokePath (curva, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (mostraPicco)
        {
            g.setColour (schema.picco.withAlpha (0.9f));
            for (int b = 0; b < numeroBande; ++b)
            {
                auto vp = normale (picco[c][b]);
                if (vp > 0.0f)
                    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f)
                                       .withCentre ({ area.getX() + ((float) b + 0.5f) * larghezza, area.getBottom() - vp * area.getHeight() }));
            }
        }
    }
}

void Spettro::disegnaSpecchio (juce::Graphics& g, juce::Rectangle<float> area)
{
    auto larghezza = area.getWidth() / (float) numeroBande;
    auto meta = area.getHeight() * 0.5f;
    auto centroY = area.getCentreY();

    juce::ColourGradient su (schema.basso, area.getX(), centroY, schema.alto, area.getX(), area.getY(), false);
    su.addColour (schema.puntoMedio, schema.medio);
    juce::ColourGradient giu (schema.basso, area.getX(), centroY, schema.alto, area.getX(), area.getBottom(), false);
    giu.addColour (schema.puntoMedio, schema.medio);

    for (int b = 0; b < numeroBande; ++b)
    {
        auto w = larghezza * 0.62f;
        auto x = area.getX() + ((float) b + 0.5f) * larghezza - w * 0.5f;

        // In mono la stessa banda verso l'alto e verso il basso; in stereo sinistro sopra, destro sotto.
        auto vSu = normale (livello[0][b]);
        auto vGiu = normale (livello[canali == 2 ? 1 : 0][b]);
        auto pSu = normale (picco[0][b]);
        auto pGiu = normale (picco[canali == 2 ? 1 : 0][b]);

        g.setGradientFill (su);
        g.fillRect (x, centroY - vSu * meta, w, vSu * meta);
        g.setGradientFill (giu);
        g.fillRect (x, centroY, w, vGiu * meta);

        if (mostraPicco)
        {
            g.setColour (schema.picco);
            if (pSu > 0.0f)  g.fillRect (x, centroY - pSu * meta - 1.0f, w, 2.0f);
            if (pGiu > 0.0f) g.fillRect (x, centroY + pGiu * meta - 1.0f, w, 2.0f);
        }
    }
}

//==============================================================================
Vu::Vu (juce::String n) : nome (std::move (n)) {}

float Vu::posizione (float vu)
{
    // La scala di un VU è lineare in tensione: 0 VU al 71% della corsa, +3 in fondo.
    return std::pow (10.0f, vu / 20.0f) / std::pow (10.0f, 3.0f / 20.0f);
}

void Vu::aggiorna (float efficaceLineare, float piccoLineare, float riferimentoDb, float secondi)
{
    bersaglio = efficaceLineare > 0.0f
                    ? juce::jmin (1.12f, posizione (juce::Decibels::gainToDecibels (efficaceLineare) + 3.01f - riferimentoDb))
                    : 0.0f;

    // Massa e smorzamento: circa 300 ms per arrivare, un filo di rimbalzo come gli strumenti veri.
    constexpr float omega = 13.0f, smorzamento = 0.78f, passo = 1.0f / 480.0f;
    for (float t = 0.0f; t < secondi; t += passo)
    {
        auto accelerazione = omega * omega * (bersaglio - lancetta) - 2.0f * smorzamento * omega * velocita;
        velocita += accelerazione * passo;
        lancetta += velocita * passo;

        if (lancetta < -0.02f) { lancetta = -0.02f; velocita = 0.0f; }
        if (lancetta > 1.1f)   { lancetta = 1.1f;   velocita = 0.0f; }
    }

    if (piccoLineare > 0.0f && juce::Decibels::gainToDecibels (piccoLineare) >= -1.0f)
        spia = 1.5f;
    else
        spia = juce::jmax (0.0f, spia - secondi);

    repaint();
}

void Vu::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colori::superficie);
    g.fillRoundedRectangle (r, 6.0f);

    auto quadrante = r.reduced (8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2721), quadrante.getCentreX(), quadrante.getY(),
                                             juce::Colour (0xff141316), quadrante.getCentreX(), quadrante.getBottom(), false));
    g.fillRoundedRectangle (quadrante, 4.0f);

    // Il perno sta sotto il bordo: si vede solo l'arco.
    constexpr float apertura = 0.82f;
    auto raggio = juce::jmin (quadrante.getHeight() * 0.86f, (quadrante.getWidth() * 0.5f - 18.0f) / std::sin (apertura));
    juce::Point<float> perno (quadrante.getCentreX(), quadrante.getBottom() + raggio * 0.12f);
    auto angolo = [&] (float p) { return -apertura + 2.0f * apertura * p; };

    juce::Graphics::ScopedSaveState salva (g);
    g.reduceClipRegion (quadrante.toNearestInt());

    juce::Path scala;
    scala.addCentredArc (perno.x, perno.y, raggio, raggio, 0.0f, angolo (0.0f), angolo (posizione (0.0f)), true);
    g.setColour (colori::testo.withAlpha (0.85f));
    g.strokePath (scala, juce::PathStrokeType (1.4f));

    juce::Path rossa;
    rossa.addCentredArc (perno.x, perno.y, raggio + 2.0f, raggio + 2.0f, 0.0f, angolo (posizione (0.0f)), angolo (1.0f), true);
    g.setColour (colori::rosso);
    g.strokePath (rossa, juce::PathStrokeType (5.0f));

    struct Tacca { float vu; const char* testo; };
    const Tacca tacche[] = { { -20, "20" }, { -10, "10" }, { -7, "7" }, { -5, "5" }, { -3, "3" }, { -2, "2" },
                             { -1, "1" }, { 0, "0" }, { 1, "1" }, { 2, "2" }, { 3, "3" } };

    g.setFont (juce::FontOptions (10.0f));
    for (auto& t : tacche)
    {
        auto a = angolo (posizione (t.vu));
        auto colore = t.vu > 0.0f ? colori::rosso : colori::testo;
        g.setColour (colore);
        g.drawLine ({ perno.getPointOnCircumference (raggio - 7.0f, a), perno.getPointOnCircumference (raggio + 4.0f, a) },
                    t.vu == 0.0f ? 2.0f : 1.2f);

        auto punto = perno.getPointOnCircumference (raggio + 14.0f, a);
        g.drawText (t.testo, juce::Rectangle<float> (22.0f, 12.0f).withCentre (punto), juce::Justification::centred);
    }

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colori::testo);
    g.drawText ("-", juce::Rectangle<float> (14.0f, 14.0f).withCentre (perno.getPointOnCircumference (raggio - 18.0f, angolo (0.0f) + 0.06f)),
                juce::Justification::centred);
    g.setColour (colori::rosso);
    g.drawText ("+", juce::Rectangle<float> (14.0f, 14.0f).withCentre (perno.getPointOnCircumference (raggio - 18.0f, angolo (1.0f) - 0.06f)),
                juce::Justification::centred);

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (20.0f).withStyle ("Light"));
    g.drawText ("VU", juce::Rectangle<float> (60.0f, 24.0f).withCentre ({ perno.x, perno.y - raggio * 0.5f }), juce::Justification::centred);

    // La spia del picco.
    auto luce = juce::jmin (1.0f, spia);
    auto centroSpia = juce::Point<float> (quadrante.getRight() - 12.0f, quadrante.getY() + 11.0f);
    if (luce > 0.0f)
    {
        g.setColour (colori::rosso.withAlpha (0.25f * luce));
        g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre (centroSpia));
    }
    g.setColour (colori::rosso.withAlpha (0.18f + 0.82f * luce));
    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (centroSpia));
    g.setFont (juce::FontOptions (9.0f));
    g.setColour (colori::secondario);
    g.drawText ("PICCO", juce::Rectangle<float> (40.0f, 12.0f).withRightX (centroSpia.x - 7.0f).withCentre ({ centroSpia.x - 30.0f, centroSpia.y }),
                juce::Justification::centredRight);

    // La lancetta, con un'ombra appena spostata.
    auto a = angolo (lancetta);
    auto punta = perno.getPointOnCircumference (raggio + 6.0f, a);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine ({ perno.translated (2.0f, 2.0f), punta.translated (2.0f, 2.0f) }, 1.8f);
    g.setColour (colori::chiaro);
    g.drawLine ({ perno, punta }, 1.6f);

    // La copertura del perno.
    auto copertura = quadrante.withTop (quadrante.getBottom() - 16.0f);
    g.setGradientFill (juce::ColourGradient (colori::superficie.brighter (0.12f), copertura.getCentreX(), copertura.getY(),
                                             colori::superficie, copertura.getCentreX(), copertura.getBottom(), false));
    g.fillRect (copertura);
    g.setColour (colori::linea);
    g.drawHorizontalLine ((int) copertura.getY(), copertura.getX(), copertura.getRight());

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (colori::secondario);
    g.drawText (nome, copertura.reduced (8.0f, 0.0f), juce::Justification::centredLeft);
}
