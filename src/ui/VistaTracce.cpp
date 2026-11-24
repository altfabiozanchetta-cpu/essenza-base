#include "VistaTracce.h"
#include "../Finestra.h"
#include "../comandi/Aiuti.h"
#include <BinaryData.h>

static juce::String operator""_u (const char* s, size_t n)    { return juce::String::fromUTF8 (s, (int) n); }

json ContestoUi::esegui (const std::string& comando, const json& argomenti)
{
    try
    {
        avvisa ({});
        return registro.esegui (comando, argomenti);
    }
    catch (const std::exception& e)
    {
        avvisa (daUtf8 (e.what()));
        return {};
    }
}

//==============================================================================
VistaTracce::VistaTracce (ContestoUi& c) : contesto (c)
{
    setOpaque (true);

    barra.setAutoHide (false);
    barra.setColour (juce::ScrollBar::thumbColourId, colori::linea.brighter (0.5f));
    barra.setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
    barra.addListener (this);
    addAndMakeVisible (barra);

    tutto.setTooltip ("Mostra tutto il brano");
    tutto.onClick = [this] { zoomTutto(); };
    addAndMakeVisible (tutto);

    gestione.setTooltip ("Ordine, nomi, colori e quanto suona ogni traccia"_u);
    gestione.setWantsKeyboardFocus (false);
    gestione.onClick = [this] { if (contesto.apriTracce) contesto.apriTracce(); };
    addAndMakeVisible (gestione);
}

void VistaTracce::resized()
{
    auto fondo = getLocalBounds().removeFromBottom (altezzaBarra);
    auto teste = fondo.removeFromLeft (larghezzaTeste).reduced (6, 1);
    tutto.setBounds (teste.removeFromRight (60));
    gestione.setBounds (teste.removeFromLeft (60));
    barra.setBounds (fondo.reduced (2, 3));
}

double VistaTracce::durataBrano() const
{
    return contesto.sessione.edit().getLength().inSeconds();
}

void VistaTracce::zoomTutto()
{
    auto larghezza = juce::jmax (100, getWidth() - larghezzaTeste);
    auto durata = durataBrano();
    if (durata <= 0.0)
        durata = 60.0;

    secondiPerPixel = juce::jlimit (0.001, 1.0, durata * 1.02 / larghezza);
    inizioVista = 0.0;
    repaint();
}

// La barra copre il brano più un quarto di schermo, e si allunga se la vista è andata oltre.
void VistaTracce::aggiornaBarra()
{
    auto visibile = juce::jmax (1, getWidth() - larghezzaTeste) * secondiPerPixel;
    auto totale = juce::jmax (durataBrano() + visibile * 0.25, inizioVista + visibile);
    barra.setRangeLimits (0.0, totale, juce::dontSendNotification);
    barra.setCurrentRange (inizioVista, visibile, juce::dontSendNotification);
}

void VistaTracce::scrollBarMoved (juce::ScrollBar*, double inizio)
{
    inizioVista = juce::jmax (0.0, inizio);
    repaint();
}

void VistaTracce::aggiorna()
{
    // Le miniature delle clip che non ci sono più (eliminate, o il progetto è cambiato).
    std::set<juce::uint64> presenti;
    for (auto* t : te::getAudioTracks (contesto.sessione.edit()))
        for (auto* c : t->getClips())
            presenti.insert (c->itemID.getRawID());

    for (auto m = miniature.begin(); m != miniature.end();)
        m = presenti.count (m->first) == 0 ? miniature.erase (m) : std::next (m);

    repaint();
}

// Il cursore è una linea: si ridisegnano solo le colonne che cambiano.
void VistaTracce::aggiornaCursore()
{
    auto& tr = contesto.sessione.edit().getTransport();
    auto x = xDaTempo (tr.getPosition().inSeconds());

    // In riproduzione la vista segue il cursore a pagine.
    if (tr.isPlaying() && (x > getWidth() - 20 || x < larghezzaTeste))
    {
        inizioVista = tr.getPosition().inSeconds();
        repaint();
        return;
    }

    if (x != xCursore)
    {
        repaint (juce::Rectangle<int> (xCursore - 1, 0, 3, getHeight()));
        repaint (juce::Rectangle<int> (x - 1, 0, 3, getHeight()));
        xCursore = x;
    }
}

//==============================================================================
juce::Rectangle<int> VistaTracce::areaTimeline() const
{
    return getLocalBounds().withTrimmedLeft (larghezzaTeste).withTrimmedTop (altezzaRighello).withTrimmedBottom (altezzaBarra);
}

int VistaTracce::xDaTempo (double s) const               { return larghezzaTeste + juce::roundToInt ((s - inizioVista) / secondiPerPixel); }
double VistaTracce::tempoDaX (int x) const               { return juce::jmax (0.0, inizioVista + (x - larghezzaTeste) * secondiPerPixel); }

// Agganciato al battito più vicino; Alt lascia libero.
double VistaTracce::agganciaAlBattito (double secondi, const juce::ModifierKeys& m) const
{
    if (m.isAltDown())
        return juce::jmax (0.0, secondi);

    auto& ts = contesto.sessione.edit().tempoSequence;
    auto battito = std::round (ts.toBeats (te::TimePosition::fromSeconds (juce::jmax (0.0, secondi))).inBeats());
    return ts.toTime (te::BeatPosition::fromBeats (battito)).inSeconds();
}

// Alla battuta più vicina, per la zona di loop; Alt lascia libero.
double VistaTracce::agganciaAllaBattuta (double secondi, const juce::ModifierKeys& m) const
{
    if (m.isAltDown())
        return juce::jmax (0.0, secondi);

    auto& ts = contesto.sessione.edit().tempoSequence;
    auto numeratore = juce::jmax (1, (int) ts.getTimeSig (0)->numerator.get());
    auto battiti = ts.toBeats (te::TimePosition::fromSeconds (juce::jmax (0.0, secondi))).inBeats();
    return ts.toTime (te::BeatPosition::fromBeats (std::round (battiti / numeratore) * numeratore)).inSeconds();
}

juce::Range<double> VistaTracce::zonaLoop() const
{
    auto& d = trascinamento;
    if (d.gesto == Gesto::loop || d.gesto == Gesto::loopInizio || d.gesto == Gesto::loopFine)
        return { juce::jmin (d.inizio, d.fine), juce::jmax (d.inizio, d.fine) };

    auto r = contesto.sessione.edit().getTransport().getLoopRange();
    return { r.getStart().inSeconds(), r.getEnd().inSeconds() };
}

// Sul righello, vicino a un bordo della zona si trascina il bordo; altrove un clic sposta il cursore e un trascinamento disegna una zona nuova.
VistaTracce::Gesto VistaTracce::gestoSulRighello (int x) const
{
    auto zona = zonaLoop();
    if (zona.getLength() > 0.0)
    {
        if (std::abs (x - xDaTempo (zona.getEnd())) <= 5)    return Gesto::loopFine;
        if (std::abs (x - xDaTempo (zona.getStart())) <= 5)  return Gesto::loopInizio;
    }

    return Gesto::posizione;
}

int VistaTracce::rigaDaY (int y) const
{
    auto riga = (y - altezzaRighello + scorrimentoRighe) / altezzaRiga;
    return y < altezzaRighello || riga >= te::getAudioTracks (contesto.sessione.edit()).size() ? -1 : riga;
}

juce::Rectangle<int> VistaTracce::rettangoloRiga (int riga) const
{
    return { 0, altezzaRighello + riga * altezzaRiga - scorrimentoRighe, getWidth(), altezzaRiga };
}

juce::Rectangle<int> VistaTracce::rettangoloClip (te::Clip& c, int riga) const
{
    auto r = rettangoloRiga (riga).reduced (0, 5);
    auto p = c.getPosition();
    auto sinistra = xDaTempo (p.getStart().inSeconds());
    return r.withX (sinistra).withWidth (juce::jmax (2, xDaTempo (p.getEnd().inSeconds()) - sinistra));
}

te::Clip* VistaTracce::clipInPunto (juce::Point<int> punto, int& riga) const
{
    riga = rigaDaY (punto.y);
    if (riga < 0 || punto.x < larghezzaTeste)
        return nullptr;

    auto* traccia = te::getAudioTracks (contesto.sessione.edit())[riga];
    auto clip = traccia->getClips();

    for (int i = clip.size(); --i >= 0;)
        if (rettangoloClip (*clip[i], riga).contains (punto))
            return clip[i];

    return nullptr;
}

te::SmartThumbnail& VistaTracce::miniatura (te::AudioClipBase& c)
{
    auto& m = miniature[c.itemID.getRawID()];

    // Senza Edit: la miniatura può sopravvivere per un istante all'Edit chiuso.
    if (m == nullptr)
        m = std::make_unique<te::SmartThumbnail> (contesto.sessione.engine, c.getAudioFile(), *this, nullptr);

    return *m;
}

//==============================================================================
void VistaTracce::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    aggiornaBarra();

    auto& sessione = contesto.sessione;
    auto tracce = te::getAudioTracks (sessione.edit());

    auto timeline = areaTimeline();
    {
        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (timeline);

        for (int riga = 0; riga < tracce.size(); ++riga)
        {
            auto* t = tracce[riga];
            auto selezionata = t == sessione.selezionata();
            auto r = rettangoloRiga (riga);

            if (selezionata)
            {
                g.setColour (colori::superficie.withAlpha (0.6f));
                g.fillRect (r);
            }

            g.setColour (colori::linea);
            g.fillRect (r.removeFromBottom (1));

            for (auto* c : t->getClips())
                disegnaClip (g, *c, rettangoloClip (*c, riga), selezionata);
        }

        disegnaFiligrana (g, timeline);

        // La zona di loop, appena accennata sulle tracce quando il loop è acceso.
        if (auto zona = zonaLoop(); zona.getLength() > 0.0 && (sessione.edit().getTransport().looping.get() || trascinamento.gesto == Gesto::loop))
        {
            g.setColour (colori::accento.withAlpha (0.05f));
            g.fillRect (timeline.withX (xDaTempo (zona.getStart())).withRight (xDaTempo (zona.getEnd())).getIntersection (timeline));
        }

        // Il rilascio previsto
        if (trascinamento.mosso && (trascinamento.gesto == Gesto::sposta || trascinamento.gesto == Gesto::bordoSinistro
                                     || trascinamento.gesto == Gesto::bordoDestro))
        {
            auto r = rettangoloRiga (trascinamento.riga).reduced (0, 5);
            auto x = xDaTempo (trascinamento.inizio);
            g.setColour (trascinamento.rifiutata ? juce::Colour (0xffc8553d) : colori::accento);
            g.drawRect (r.withX (x).withWidth (juce::jmax (2, xDaTempo (trascinamento.fine) - x)), trascinamento.rifiutata ? 2 : 1);
        }
    }

    disegnaRighello (g);
    disegnaTeste (g);

    // La fascia della barra di scorrimento copre le righe che scendono fin qui.
    auto fondo = getLocalBounds().removeFromBottom (altezzaBarra);
    g.setColour (colori::fondo);
    g.fillRect (fondo);
    g.setColour (colori::linea);
    g.fillRect (fondo.removeFromTop (1));
}

// Il gufo al centro della timeline, fermo mentre le tracce scorrono: si vede appena, sopra le clip come un velo.
void VistaTracce::disegnaFiligrana (juce::Graphics& g, juce::Rectangle<int> timeline)
{
    auto lato = juce::roundToInt (juce::jmin (timeline.getWidth(), timeline.getHeight()) * 0.86f);

    if (lato < 40)
        return;

    if (filigrana.getWidth() != lato)
    {
        auto originale = juce::ImageCache::getFromMemory (Risorse::gufo_png, Risorse::gufo_pngSize);
        filigrana = originale.rescaled (lato, lato, juce::Graphics::highResamplingQuality);
    }

    g.setOpacity (0.06f);
    g.drawImageAt (filigrana, timeline.getCentreX() - lato / 2, timeline.getCentreY() - lato / 2);
    g.setOpacity (1.0f);
}

void VistaTracce::paintOverChildren (juce::Graphics& g)
{
    auto x = xDaTempo (contesto.sessione.edit().getTransport().getPosition().inSeconds());

    if (x >= larghezzaTeste)
    {
        g.setColour (colori::accento);
        g.fillRect (x, 0, 1, getHeight() - altezzaBarra);
    }
}

void VistaTracce::disegnaClip (juce::Graphics& g, te::Clip& c, juce::Rectangle<int> r, bool tracciaSelezionata)
{
    auto selezionata = c.itemID == contesto.clipSelezionata;
    auto tinta = tracciaSelezionata ? colori::accento : colori::secondario;

    g.setColour (tracciaSelezionata ? colori::accento.withAlpha (0.14f) : colori::superficie.brighter (0.08f));
    g.fillRoundedRectangle (r.toFloat(), 2.0f);

    auto interno = r.reduced (1);

    if (auto* a = dynamic_cast<te::AudioClipBase*> (&c))
    {
        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (interno);
        g.setColour (tinta);
        auto inizio = c.getPosition().getOffset();
        miniatura (*a).drawChannels (g, interno, te::TimeRange (te::TimePosition() + inizio, c.getPosition().getLength()), 1.0f);
    }
    else if (auto* m = dynamic_cast<te::MidiClip*> (&c))
    {
        disegnaNoteInMiniatura (g, *m, interno, tinta);
    }

    g.setColour (colori::testo.withAlpha (0.85f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (c.getName(), r.reduced (5, 2).removeFromTop (14), juce::Justification::left, true);

    if (selezionata)
    {
        g.setColour (colori::chiaro);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 2.0f, 1.0f);
    }
}

void VistaTracce::disegnaNoteInMiniatura (juce::Graphics& g, te::MidiClip& c, juce::Rectangle<int> r, juce::Colour tinta)
{
    auto& sequenza = c.getSequence();
    if (sequenza.isEmpty())
        return;

    auto gamma = sequenza.getNoteNumberRange();
    auto altezzaNota = juce::jlimit (2.0f, 6.0f, (float) r.getHeight() / (float) juce::jmax (1, gamma.getLength() + 1));
    auto battitiClip = juce::jmax (0.001, c.getLengthInBeats().inBeats());
    auto scala = (double) r.getWidth() / battitiClip;

    g.setColour (tinta);

    for (auto* n : sequenza.getNotes())
    {
        auto proporzione = gamma.getLength() == 0 ? 0.5f : (float) (n->getNoteNumber() - gamma.getStart()) / (float) gamma.getLength();
        auto y = (float) r.getBottom() - altezzaNota - proporzione * ((float) r.getHeight() - altezzaNota);
        auto x = (float) (r.getX() + n->getStartBeat().inBeats() * scala);
        g.fillRect (x, y, juce::jmax (1.0f, (float) (n->getLengthBeats().inBeats() * scala)), altezzaNota);
    }
}

void VistaTracce::disegnaRighello (juce::Graphics& g)
{
    auto& edit = contesto.sessione.edit();
    auto& ts = edit.tempoSequence;
    auto& tr = edit.getTransport();

    auto righello = getLocalBounds().withHeight (altezzaRighello);
    g.setColour (colori::superficie);
    g.fillRect (righello);

    auto timeline = righello.withTrimmedLeft (larghezzaTeste);

    // La zona di loop: ambra se il loop è acceso, grigia se è spento ma la zona resta.
    if (auto zona = zonaLoop(); zona.getLength() > 0.0)
    {
        auto acceso = tr.looping.get() || trascinamento.gesto == Gesto::loop;
        auto banda = timeline.withX (xDaTempo (zona.getStart())).withRight (xDaTempo (zona.getEnd()));
        auto tinta = acceso ? colori::accento : colori::secondario;

        g.setColour (tinta.withAlpha (acceso ? 0.35f : 0.18f));
        g.fillRect (banda.getIntersection (timeline));
        g.setColour (tinta.withAlpha (acceso ? 0.9f : 0.5f));

        for (auto x : { banda.getX(), banda.getRight() - 2 })
            if (x >= larghezzaTeste - 1)
                g.fillRect (x, righello.getY(), 2, righello.getHeight());
    }

    // Una tacca per battuta, abbastanza distanti da leggerle.
    auto numeratore = juce::jmax (1, (int) ts.getTimeSig (0)->numerator.get());
    auto secondiBattuta = ts.toTime (te::BeatPosition::fromBeats ((double) numeratore)).inSeconds();
    auto passo = 1;
    while (secondiBattuta * passo / secondiPerPixel < 44.0)
        passo *= 2;

    g.setFont (juce::FontOptions (11.0f));

    for (int battuta = 0; ; battuta += passo)
    {
        auto x = xDaTempo (ts.toTime (te::BeatPosition::fromBeats ((double) (battuta * numeratore))).inSeconds());
        if (x > getWidth())
            break;

        if (x >= larghezzaTeste)
        {
            g.setColour (colori::linea);
            g.fillRect (x, altezzaRighello, 1, getHeight() - altezzaRighello);
            g.setColour (colori::secondario);
            g.drawText (juce::String (battuta + 1), x + 4, 0, 40, altezzaRighello, juce::Justification::centredLeft);
        }
    }

    g.setColour (colori::superficie);
    g.fillRect (0, 0, larghezzaTeste, altezzaRighello);
}

void VistaTracce::disegnaTeste (juce::Graphics& g)
{
    auto& sessione = contesto.sessione;
    auto tracce = te::getAudioTracks (sessione.edit());

    auto colonna = getLocalBounds().withWidth (larghezzaTeste).withTrimmedTop (altezzaRighello);
    g.setColour (colori::fondo);
    g.fillRect (colonna);

    juce::Graphics::ScopedSaveState salva (g);
    g.reduceClipRegion (colonna);

    for (int riga = 0; riga < tracce.size(); ++riga)
    {
        auto* t = tracce[riga];
        auto selezionata = t == sessione.selezionata();
        auto r = rettangoloRiga (riga).withWidth (larghezzaTeste);

        if (selezionata)
        {
            g.setColour (colori::superficie);
            g.fillRect (r);
            g.setColour (colori::accento);
            g.fillRect (r.withWidth (2));
        }

        g.setColour (colori::linea);
        g.fillRect (r.withTop (r.getBottom() - 1));

        // Il colore scelto nella finestra Tracce: sul nome e in una sottile fascia a sinistra.
        auto colore = t->getColour();
        auto colorata = colore.getAlpha() > 0;

        if (colorata)
        {
            g.setColour (colore.withAlpha (selezionata ? 1.0f : 0.7f));
            g.fillRect (r.withWidth (selezionata ? 4 : 3).withTrimmedBottom (1));
        }

        g.setColour (colorata ? (selezionata ? colore.brighter (0.25f) : colore) : selezionata ? colori::chiaro : colori::testo);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (t->getName(), r.reduced (12, 0).withBottom (r.getY() + 36), juce::Justification::centredLeft, true);

        auto stato = juce::String (t->isMuted (false) ? "muto" : "");
        if (t->isSolo (false))
            stato << (stato.isEmpty() ? "" : "  ") << "solo";

        if (auto* ingresso = ingressoArmato (*t))
            stato << (stato.isEmpty() ? "" : "  ") << "R " << ingresso->getInputDevice().getName();

        if (stato.isNotEmpty())
        {
            g.setColour (colori::accento);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (stato, r.reduced (12, 0).withTop (r.getY() + 34).withHeight (16), juce::Justification::centredLeft);
        }
    }

    g.setColour (colori::linea);
    g.fillRect (larghezzaTeste - 1, altezzaRighello, 1, getHeight());
}

//==============================================================================
void VistaTracce::mouseMove (const juce::MouseEvent& e)
{
    if (e.y < altezzaRighello)
    {
        setMouseCursor (e.x >= larghezzaTeste && gestoSulRighello (e.x) != Gesto::posizione ? juce::MouseCursor::LeftRightResizeCursor
                                                                                           : juce::MouseCursor::NormalCursor);
        return;
    }

    int riga = -1;
    auto* c = clipInPunto (e.getPosition(), riga);

    if (c != nullptr)
    {
        auto r = rettangoloClip (*c, riga);
        setMouseCursor (e.x < r.getX() + 6 || e.x > r.getRight() - 6 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    else
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }
}

void VistaTracce::mouseDown (const juce::MouseEvent& e)
{
    trascinamento = {};
    auto tracce = te::getAudioTracks (contesto.sessione.edit());

    // Righello: un clic sposta il cursore (al rilascio), un trascinamento disegna la zona di loop, i bordi della zona si trascinano.
    if (e.y < altezzaRighello)
    {
        if (e.x < larghezzaTeste)
            return;

        auto zona = zonaLoop();
        trascinamento.gesto = gestoSulRighello (e.x);
        trascinamento.puntoPremuto = tempoDaX (e.x);

        if (trascinamento.gesto == Gesto::posizione)
        {
            trascinamento.inizio = trascinamento.fine = agganciaAllaBattuta (trascinamento.puntoPremuto, e.mods);
        }
        else
        {
            trascinamento.inizio = zona.getStart();
            trascinamento.fine = zona.getEnd();
        }

        return;
    }

    int riga = -1;
    auto* clip = clipInPunto (e.getPosition(), riga);

    if (riga < 0)
        riga = rigaDaY (e.y);

    if (riga < 0)
    {
        contesto.clipSelezionata = {};
        repaint();
        return;
    }

    if (tracce[riga] != contesto.sessione.selezionata())
        contesto.esegui ("traccia_seleziona", { { "traccia", riga + 1 } });

    if (e.x < larghezzaTeste)
    {
        if (e.mods.isPopupMenu())
            menuTraccia (riga);

        return;
    }

    contesto.clipSelezionata = clip != nullptr ? clip->itemID : te::EditItemID();
    contesto.sessione.sendChangeMessage();   // il pannello Note segue la clip selezionata

    if (clip == nullptr)
    {
        repaint();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        menuClip (*clip, riga);
        return;
    }

    auto r = rettangoloClip (*clip, riga);
    trascinamento.clip = clip->itemID;
    trascinamento.riga = riga;
    trascinamento.inizio = clip->getPosition().getStart().inSeconds();
    trascinamento.fine = clip->getPosition().getEnd().inSeconds();
    trascinamento.presaInClip = tempoDaX (e.x) - trascinamento.inizio;
    trascinamento.gesto = e.x < r.getX() + 6 ? Gesto::bordoSinistro
                        : e.x > r.getRight() - 6 ? Gesto::bordoDestro
                        : Gesto::sposta;
    repaint();
}

void VistaTracce::mouseDrag (const juce::MouseEvent& e)
{
    auto& d = trascinamento;
    auto t = agganciaAlBattito (tempoDaX (e.x), e.mods);

    switch (d.gesto)
    {
        case Gesto::posizione:
            if (e.getDistanceFromDragStart() <= 3)
                break;

            d.gesto = Gesto::loop;
            [[fallthrough]];

        case Gesto::loop:
            d.fine = agganciaAllaBattuta (tempoDaX (e.x), e.mods);
            d.mosso = true;
            break;

        case Gesto::loopInizio:
        case Gesto::loopFine:
            // Il bordo preso segue il mouse; se passa oltre l'altro, i ruoli si scambiano al rilascio.
            (d.gesto == Gesto::loopInizio ? d.inizio : d.fine) = agganciaAllaBattuta (tempoDaX (e.x), e.mods);
            d.mosso = true;
            break;

        case Gesto::sposta:
        {
            auto durata = d.fine - d.inizio;
            auto inizio = agganciaAlBattito (tempoDaX (e.x) - d.presaInClip, e.mods);
            d.mosso = d.mosso || e.getDistanceFromDragStart() > 3;
            d.inizio = inizio;
            d.fine = inizio + durata;

            auto riga = rigaDaY (e.y);
            if (riga >= 0)
            {
                d.riga = riga;

                auto& edit = contesto.sessione.edit();
                auto* traccia = te::getAudioTracks (edit)[riga];
                auto* clip = te::findClipForID (edit, d.clip);
                d.rifiutata = clip != nullptr && clip->getClipTrack() != traccia && ! tracciaAccetta (*traccia, tipoClip (*clip));
            }
            break;
        }

        case Gesto::bordoSinistro:
            d.inizio = juce::jmin (t, d.fine - 0.01);
            d.mosso = true;
            break;

        case Gesto::bordoDestro:
            d.fine = juce::jmax (t, d.inizio + 0.01);
            d.mosso = true;
            break;

        case Gesto::niente:
            break;
    }

    repaint();
}

void VistaTracce::mouseUp (const juce::MouseEvent&)
{
    concludiTrascinamento();
}

void VistaTracce::concludiTrascinamento()
{
    auto d = trascinamento;
    trascinamento = {};

    if (d.gesto == Gesto::posizione)
    {
        contesto.esegui ("trasporto", { { "azione", "vai" }, { "posizione_s", d.puntoPremuto } });
    }
    else if (d.gesto == Gesto::loop || d.gesto == Gesto::loopInizio || d.gesto == Gesto::loopFine)
    {
        // Inizio e fine sulla stessa battuta: non è una zona, si lascia quella di prima.
        if (d.mosso && std::abs (d.fine - d.inizio) > 0.01)
            contesto.esegui ("trasporto", { { "loop", { { "inizio_s", juce::jmin (d.inizio, d.fine) }, { "fine_s", juce::jmax (d.inizio, d.fine) } } } });
    }
    else if (d.mosso)
    {
        auto tracce = te::getAudioTracks (contesto.sessione.edit());

        for (int riga = 0; riga < tracce.size(); ++riga)
        {
            auto clip = tracce[riga]->getClips();

            for (int i = 0; i < clip.size(); ++i)
            {
                if (clip[i]->itemID != d.clip)
                    continue;

                json a = { { "traccia", riga + 1 }, { "clip", i + 1 } };

                if (d.gesto == Gesto::sposta)
                {
                    a["posizione_s"] = d.inizio;
                    if (d.riga != riga)
                        a["traccia_destinazione"] = d.riga + 1;

                    contesto.esegui ("clip_sposta", a);
                }
                else if (d.gesto == Gesto::bordoSinistro)
                {
                    a["inizio_s"] = d.inizio;
                    contesto.esegui ("clip_ridimensiona", a);
                }
                else if (d.gesto == Gesto::bordoDestro)
                {
                    a["fine_s"] = d.fine;
                    contesto.esegui ("clip_ridimensiona", a);
                }

                repaint();
                return;
            }
        }
    }

    repaint();
}

void VistaTracce::mouseDoubleClick (const juce::MouseEvent& e)
{
    // Sul righello il doppio clic toglie la zona: il loop, se è acceso, torna al brano intero.
    if (e.y < altezzaRighello)
    {
        if (e.x >= larghezzaTeste)
            contesto.esegui ("trasporto", { { "loop", "togli_zona" } });

        return;
    }

    int riga = -1;
    auto* clip = clipInPunto (e.getPosition(), riga);
    riga = rigaDaY (e.y);

    if (riga < 0)
    {
        // Sotto l'ultima traccia: una traccia nuova.
        contesto.esegui ("traccia_aggiungi");
        return;
    }

    if (e.x < larghezzaTeste)
    {
        chiediNomeTraccia (riga);
        return;
    }

    if (clip != nullptr)
    {
        if (dynamic_cast<te::MidiClip*> (clip) != nullptr)
            contesto.apriNote();

        return;
    }

    // Spazio vuoto: una clip MIDI di una battuta.
    auto risposta = contesto.esegui ("midi_clip_crea", { { "traccia", riga + 1 }, { "posizione_s", agganciaAlBattito (tempoDaX (e.x), e.mods) }, { "battute", 1 } });

    if (risposta.is_object())
    {
        auto clip2 = te::getAudioTracks (contesto.sessione.edit())[riga]->getClips();
        auto numero = risposta.value ("clip", 0);
        if (numero >= 1 && numero <= clip2.size())
        {
            contesto.clipSelezionata = clip2[numero - 1]->itemID;
            contesto.sessione.sendChangeMessage();
            contesto.apriNote();
        }
    }
}

void VistaTracce::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown())
    {
        // Zoom attorno al punto sotto il mouse.
        auto ancora = tempoDaX (e.x);
        secondiPerPixel = juce::jlimit (0.001, 1.0, secondiPerPixel * (w.deltaY > 0 ? 0.8 : 1.25));
        inizioVista = juce::jmax (0.0, ancora - (e.x - larghezzaTeste) * secondiPerPixel);
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        auto delta = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        inizioVista = juce::jmax (0.0, inizioVista - delta * 200.0 * secondiPerPixel);
    }
    else
    {
        auto totale = te::getAudioTracks (contesto.sessione.edit()).size() * altezzaRiga;
        scorrimentoRighe = juce::jlimit (0, juce::jmax (0, totale - (getHeight() - altezzaRighello - altezzaBarra)),
                                         scorrimentoRighe - juce::roundToInt (w.deltaY * 120.0f));
    }

    repaint();
}

//==============================================================================
void VistaTracce::menuTraccia (int riga)
{
    juce::PopupMenu m;
    m.addItem ("Rinomina", [this, riga] { chiediNomeTraccia (riga); });
    m.addItem ("Nuova traccia", [this] { contesto.esegui ("traccia_aggiungi"); });
    m.addSeparator();
    m.addItem ("Elimina traccia", [this, riga] { contesto.esegui ("traccia_rimuovi", { { "traccia", riga + 1 } }); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void VistaTracce::menuClip (te::Clip& c, int riga)
{
    auto traccia = riga + 1;
    auto numero = te::getAudioTracks (contesto.sessione.edit())[riga]->getClips().indexOf (&c) + 1;

    juce::PopupMenu m;
    m.addItem ("Taglia al cursore", [this, traccia, numero] { contesto.esegui ("clip_taglia", { { "traccia", traccia }, { "clip", numero } }); });
    m.addItem ("Elimina clip", [this, traccia, numero] { contesto.esegui ("clip_rimuovi", { { "traccia", traccia }, { "clip", numero } }); });

    // Una clip audio va a un campionatore: su una traccia nuova o su una che ne ha già uno.
    if (dynamic_cast<te::AudioClipBase*> (&c) != nullptr)
    {
        juce::PopupMenu campionatori;
        campionatori.addItem ("Traccia nuova", [this, traccia, numero] {
            contesto.esegui ("campionatore_carica", { { "clip_traccia", traccia }, { "clip", numero } });
        });

        auto tracce = te::getAudioTracks (contesto.sessione.edit());
        for (int i = 0; i < tracce.size(); ++i)
            for (auto* p : tracce[i]->pluginList)
                if (p->getName().containsIgnoreCase ("Essenza Campionatore"))
                {
                    campionatori.addItem (juce::String (i + 1) + "  " + tracce[i]->getName(), [this, traccia, numero, i] {
                        contesto.esegui ("campionatore_carica", { { "clip_traccia", traccia }, { "clip", numero }, { "traccia", i + 1 } });
                    });
                    break;
                }

        m.addSeparator();
        m.addSubMenu ("Manda al campionatore", campionatori);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void VistaTracce::chiediNomeTraccia (int riga)
{
    auto* traccia = te::getAudioTracks (contesto.sessione.edit())[riga];

    auto* finestra = new juce::AlertWindow ("Nome della traccia", {}, juce::MessageBoxIconType::NoIcon, this);
    finestra->addTextEditor ("nome", traccia->getName());
    finestra->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    finestra->addButton ("Annulla", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    finestra->enterModalState (true, juce::ModalCallbackFunction::create ([this, finestra, riga] (int scelta)
    {
        if (scelta == 1)
            contesto.esegui ("traccia_rinomina", { { "traccia", riga + 1 }, { "nome", utf8 (finestra->getTextEditorContents ("nome")) } });
    }), true);
}

//==============================================================================
bool VistaTracce::isInterestedInFileDrag (const juce::StringArray& file)
{
    for (auto& f : file)
        if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff")
             || f.endsWithIgnoreCase (".flac") || f.endsWithIgnoreCase (".ogg") || f.endsWithIgnoreCase (".mp3"))
            return true;

    return false;
}

void VistaTracce::filesDropped (const juce::StringArray& file, int x, int y)
{
    auto riga = rigaDaY (y);
    auto posizione = x >= larghezzaTeste ? agganciaAlBattito (tempoDaX (x), {}) : 0.0;

    for (auto& f : file)
    {
        json a = { { "percorso", utf8 (f) }, { "posizione_s", posizione } };
        if (riga >= 0)
            a["traccia"] = riga + 1;

        contesto.esegui ("audio_importa", a);
    }
}

json VistaTracce::argomentiClipSelezionata() const
{
    auto tracce = te::getAudioTracks (contesto.sessione.edit());

    for (int riga = 0; riga < tracce.size(); ++riga)
    {
        auto clip = tracce[riga]->getClips();

        for (int i = 0; i < clip.size(); ++i)
            if (clip[i]->itemID == contesto.clipSelezionata)
                return { { "traccia", riga + 1 }, { "clip", i + 1 } };
    }

    return {};
}
