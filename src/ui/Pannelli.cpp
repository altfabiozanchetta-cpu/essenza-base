#include "Pannelli.h"
#include "../Finestra.h"
#include "../comandi/Aiuti.h"

static juce::String operator""_u (const char* s, size_t n)    { return juce::String::fromUTF8 (s, (int) n); }

//==============================================================================
// Mixer: una striscia per traccia, e in fondo quella del master (traccia nullptr).
class PannelloMixer::Striscia : public juce::Component
{
public:
    Striscia (ContestoUi& c, te::AudioTrack* t) : contesto (c), id (t != nullptr ? t->itemID : te::EditItemID()), eMasterStriscia (t == nullptr)
    {
        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        fader.setRange (0.0, 1.0);
        fader.setWantsKeyboardFocus (false);
        fader.onValueChange = [this]
        {
            if (! aggiornando)
                comando ({ { "volume", fader.getValue() } });
        };

        muto.setClickingTogglesState (false);
        solo.setClickingTogglesState (false);
        muto.setWantsKeyboardFocus (false);
        solo.setWantsKeyboardFocus (false);
        muto.onClick = [this] { comando ({ { "muto", "alterna" } }); };
        solo.onClick = [this] { comando ({ { "solo", "alterna" } }); };

        arma.setWantsKeyboardFocus (false);
        arma.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0533a));
        arma.onClick = [this] { comando ({ { "armata", "alterna" } }, "traccia_arm"); };

        ingresso.setWantsKeyboardFocus (false);
        ingresso.onClick = [this] { menuIngressi(); };

        catena.setWantsKeyboardFocus (false);
        catena.onClick = [this]
        {
            contesto.catenaMaster = true;
            contesto.sessione.sendChangeMessage();
            contesto.apriPlugin();
        };

        addAndMakeVisible (fader);
        addChildComponent (muto);
        addChildComponent (solo);
        addChildComponent (arma);
        addChildComponent (ingresso);
        addChildComponent (catena);

        muto.setVisible (! eMasterStriscia);
        solo.setVisible (! eMasterStriscia);
        arma.setVisible (! eMasterStriscia);
        ingresso.setVisible (! eMasterStriscia);
        catena.setVisible (eMasterStriscia);

        aggiorna (t, false);
    }

    ~Striscia() override
    {
        if (misuratore != nullptr)
            misuratore->removeClient (cliente);
    }

    te::EditItemID idTraccia() const    { return id; }

    void aggiorna (te::AudioTrack* t, bool selezionata_)
    {
        auto& edit = contesto.sessione.edit();

        nome = t != nullptr ? t->getName() : juce::String ("Master");
        coloreNome = t != nullptr ? t->getColour() : juce::Colour();
        selezionata = selezionata_;
        aggiornando = true;

        if (auto* v = t != nullptr ? t->getVolumePlugin() : edit.getMasterVolumePlugin().get())
        {
            fader.setValue (v->getSliderPos(), juce::dontSendNotification);
            decibel = v->getVolumeDb();
        }

        aggiornando = false;

        if (t != nullptr)
        {
            // Armata su un ingresso audio mostra quello che entra: si vede se il segnale arriva prima di registrare.
            // Riaprendo un file le tracce hanno gli stessi id: la striscia resta, ma il misuratore è nuovo.
            auto* armato = ingressoArmato (*t);
            auto* m = t->getLevelMeterPlugin();

            if (armato != nullptr && armato->getInputDevice().getDeviceType() == te::InputDevice::waveDevice)
                aggancia (&armato->getInputDevice().levelMeasurer);
            else
                aggancia (m != nullptr ? &m->measurer : nullptr);

            ingresso.setButtonText (ingressoDellaTraccia (*t));

            // Un bus non registra: niente arm né ingresso.
            auto registrabile = numeroBus (*t) < 0;
            arma.setVisible (registrabile);
            ingresso.setVisible (registrabile);

            muto.setToggleState (t->isMuted (false), juce::dontSendNotification);
            solo.setToggleState (t->isSolo (false), juce::dontSendNotification);
            arma.setToggleState (ingressoArmato (*t) != nullptr, juce::dontSendNotification);
        }
        else
        {
            auto quanti = edit.getMasterPluginList().size();
            catena.setButtonText (quanti > 0 ? "Plugin (" + juce::String (quanti) + ")" : juce::String ("Plugin"));
        }

        repaint();
    }

    void aggiornaLivello()
    {
        // Il misuratore del master vive nel contesto di riproduzione, che cambia col progetto e con la scheda audio.
        if (eMasterStriscia)
        {
            auto* contestoAudio = contesto.sessione.edit().getCurrentPlaybackContext();
            aggancia (contestoAudio != nullptr ? &contestoAudio->masterLevels : nullptr);
        }

        // Il massimo dei due canali, con una discesa lenta come uno strumento vero.
        auto db = juce::jmax (cliente.getAndClearAudioLevel (0).dB, cliente.getAndClearAudioLevel (1).dB);
        livello = juce::jmax (db, livello - 1.5f);
        repaint (areaLivello());
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (3, 0);
        g.setColour (selezionata ? colori::superficie.brighter (0.06f) : colori::superficie);
        g.fillRoundedRectangle (r.toFloat(), 3.0f);

        g.setColour (eMasterStriscia ? colori::accento : coloreNome.getAlpha() > 0 ? coloreNome : selezionata ? colori::chiaro : colori::testo);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (nome, r.reduced (8, 0).withHeight (26).withY (r.getY() + 4), juce::Justification::centredLeft, true);

        g.setColour (colori::secondario);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String (decibel, 1) + " dB", r.reduced (8, 0).withTop (r.getBottom() - 22), juce::Justification::centredLeft);

        auto m = areaLivello();
        g.setColour (colori::fondo);
        g.fillRect (m);

        auto proporzione = juce::jlimit (0.0f, 1.0f, (livello + 60.0f) / 66.0f);
        auto pieno = m.withTop (m.getBottom() - juce::roundToInt (proporzione * (float) m.getHeight()));
        g.setColour (livello > 0.0f ? juce::Colour (0xffe0533a) : colori::accento);
        g.fillRect (pieno);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (11, 0).withTrimmedTop (32).withTrimmedBottom (26);
        auto bottoni = r.removeFromTop (26);
        catena.setBounds (bottoni);
        auto larghezza = (bottoni.getWidth() - 6) / 3;
        muto.setBounds (bottoni.removeFromLeft (larghezza));
        bottoni.removeFromLeft (3);
        solo.setBounds (bottoni.removeFromLeft (larghezza));
        bottoni.removeFromLeft (3);
        arma.setBounds (bottoni);
        r.removeFromTop (3);
        ingresso.setBounds (r.removeFromTop (24));
        r.removeFromTop (8);
        r.removeFromRight (16);
        fader.setBounds (r);
    }

private:
    void aggancia (te::LevelMeasurer* attuale)
    {
        if (misuratore.get() == attuale)
            return;

        if (misuratore != nullptr)
            misuratore->removeClient (cliente);

        misuratore = attuale;

        if (attuale != nullptr)
            attuale->addClient (cliente);
    }

    juce::Rectangle<int> areaLivello() const
    {
        return getLocalBounds().reduced (11, 0).withTrimmedTop (93).withTrimmedBottom (26).removeFromRight (10);
    }

    // Il numero di questa traccia adesso (da 1), 0 se non c'è più.
    int numeroTraccia() const
    {
        auto tracce = te::getAudioTracks (contesto.sessione.edit());

        for (int i = 0; i < tracce.size(); ++i)
            if (tracce[i]->itemID == id)
                return i + 1;

        return 0;
    }

    void comando (json argomenti, const char* nome = "mix_imposta")
    {
        if (eMasterStriscia)
        {
            argomenti["traccia"] = "master";
            contesto.esegui (nome, argomenti);
        }
        else if (auto numero = numeroTraccia())
        {
            argomenti["traccia"] = numero;
            contesto.esegui (nome, argomenti);
        }
    }

    void menuIngressi()
    {
        auto risposta = contesto.esegui ("ingressi");
        if (! risposta.is_object())
            return;

        auto elenco = risposta["ingressi"];
        auto coppie = risposta["coppie"];
        auto attuale = ingresso.getButtonText();

        auto* traccia = te::getAudioTracks (contesto.sessione.edit())[numeroTraccia() - 1];
        auto monitor = traccia != nullptr && (bool) traccia->state.getProperty (idMonitor, false);

        // Gli id dicono da dove viene la voce: da 1 gli ingressi, poi le voci fisse, da 2000 le coppie.
        constexpr int idTastiere = 1000, idMonitor = 1001, idCoppie = 2000;

        juce::PopupMenu menu, stereo;

        for (size_t i = 0; i < elenco.size(); ++i)
            if (elenco[i]["tipo"] == "audio")
                menu.addItem ((int) i + 1, daUtf8 (elenco[i]["nome"].get<std::string>()), true, daUtf8 (elenco[i]["nome"].get<std::string>()) == attuale);

        menu.addSeparator();
        menu.addItem (idTastiere, nomeTastiere, true, attuale == nomeTastiere);

        for (size_t i = 0; i < elenco.size(); ++i)
            if (elenco[i]["tipo"] == "midi")
                menu.addItem ((int) i + 1, daUtf8 (elenco[i]["nome"].get<std::string>()), true, daUtf8 (elenco[i]["nome"].get<std::string>()) == attuale);

        for (size_t i = 0; i < coppie.size(); ++i)
            stereo.addItem (idCoppie + (int) i, daUtf8 (coppie[i]["nomi"].get<std::string>()), true, coppie[i]["stereo"].get<bool>());

        menu.addSeparator();
        menu.addSubMenu ("Coppie stereo", stereo);
        menu.addItem (idMonitor, "Ascolta l'ingresso (monitor)", true, monitor);

        juce::Component::SafePointer<Striscia> sicura (this);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ingresso), [sicura, elenco, coppie, monitor] (int scelta)
        {
            if (sicura == nullptr || scelta == 0)
                return;

            if (scelta == idMonitor)
                sicura->comando ({ { "monitor", ! monitor } }, "traccia_ingresso");
            else if (scelta == idTastiere)
                sicura->comando ({ { "ingresso", utf8 (nomeTastiere) } }, "traccia_ingresso");
            else if (scelta >= idCoppie)
            {
                auto& coppia = coppie[(size_t) scelta - idCoppie];
                sicura->contesto.esegui ("ingresso_stereo", { { "canale", coppia["canale"] }, { "stereo", ! coppia["stereo"].get<bool>() } });
            }
            else
                sicura->comando ({ { "ingresso", elenco[(size_t) scelta - 1]["nome"] } }, "traccia_ingresso");
        });
    }

    ContestoUi& contesto;
    const te::EditItemID id;
    const bool eMasterStriscia;

    juce::Slider fader;
    juce::TextButton muto { "M" }, solo { "S" }, arma { "R" }, ingresso, catena { "Plugin" };

    juce::WeakReference<te::LevelMeasurer> misuratore;
    te::LevelMeasurer::Client cliente;
    float livello = -100.0f, decibel = 0.0f;
    juce::String nome;
    juce::Colour coloreNome;   // trasparente: nessun colore scelto
    bool selezionata = false, aggiornando = false;
};

PannelloMixer::PannelloMixer (ContestoUi& c) : contesto (c)
{
    master = std::make_unique<Striscia> (contesto, nullptr);
    addAndMakeVisible (*master);

    vista.setViewedComponent (&fascia, false);
    vista.setScrollBarsShown (false, true, false, true);
    vista.setScrollBarThickness (8);
    vista.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId, colori::linea.brighter (0.5f));
    addAndMakeVisible (vista);
}

PannelloMixer::~PannelloMixer() = default;

void PannelloMixer::aggiorna()
{
    auto tracce = te::getAudioTracks (contesto.sessione.edit());

    auto uguali = strisce.size() == tracce.size();
    for (int i = 0; uguali && i < tracce.size(); ++i)
        uguali = strisce[i]->idTraccia() == tracce[i]->itemID;

    if (! uguali)
    {
        strisce.clear();
        for (auto* t : tracce)
            fascia.addAndMakeVisible (strisce.add (new Striscia (contesto, t)));

        resized();
        ultimaSelezionata = {};   // le strisce sono nuove: si riporta in vista la selezionata
    }

    for (int i = 0; i < tracce.size(); ++i)
        strisce[i]->aggiorna (tracce[i], tracce[i] == contesto.sessione.selezionata());

    master->aggiorna (nullptr, false);

    auto* sel = contesto.sessione.selezionata();
    auto id = sel != nullptr ? sel->itemID : te::EditItemID();
    if (id != ultimaSelezionata)
    {
        ultimaSelezionata = id;
        mostraSelezionata();
    }
}

void PannelloMixer::mostraSelezionata()
{
    for (auto* s : strisce)
    {
        if (s->idTraccia() != ultimaSelezionata)
            continue;

        auto inizio = s->getX(), fine = s->getRight();
        auto visibile = vista.getViewArea();
        if (inizio >= visibile.getX() && fine <= visibile.getRight())
            return;

        vista.setViewPosition (inizio + larghezzaStriscia / 2 - visibile.getWidth() / 2, 0);   // il Viewport limita da sé ai bordi
        return;
    }
}

void PannelloMixer::aggiornaLivelli()
{
    if (isShowing())
    {
        for (auto* s : strisce)
            s->aggiornaLivello();

        master->aggiornaLivello();
    }
}

void PannelloMixer::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
}

void PannelloMixer::resized()
{
    auto r = getLocalBounds().reduced (margine);

    master->setBounds (r.removeFromRight (larghezzaStriscia));
    r.removeFromRight (margine);

    // La barra compare solo quando le tracce non entrano: l'altezza delle strisce le lascia sempre posto,
    // così il mixer non cambia misura quando si aggiunge una traccia.
    vista.setBounds (r);
    auto altezza = r.getHeight() - vista.getScrollBarThickness() - 2;
    fascia.setSize (juce::jmax (r.getWidth(), strisce.size() * larghezzaStriscia), altezza);

    for (int i = 0; i < strisce.size(); ++i)
        strisce[i]->setBounds (i * larghezzaStriscia, 0, larghezzaStriscia, altezza);

    mostraSelezionata();
}

//==============================================================================
// Note: un piano roll della clip MIDI selezionata.
PannelloNote::PannelloNote (ContestoUi& c) : contesto (c)
{
    titolo.setColour (juce::Label::textColourId, colori::testo);
    addAndMakeVisible (titolo);

    quantizza.setWantsKeyboardFocus (false);
    quantizza.onClick = [this]
    {
        auto a = argomenti();
        if (a.is_object())
        {
            a["griglia"] = "1/16";
            contesto.esegui ("midi_quantizza", a);
        }
    };
    addAndMakeVisible (quantizza);
}

te::MidiClip* PannelloNote::clipCorrente() const
{
    for (auto* t : te::getAudioTracks (contesto.sessione.edit()))
        for (auto* c : t->getClips())
            if (c->itemID == contesto.clipSelezionata)
                return dynamic_cast<te::MidiClip*> (c);

    return nullptr;
}

json PannelloNote::argomenti() const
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

void PannelloNote::aggiorna()
{
    if (gesto != Gesto::niente)
        return;

    note.clear();
    auto* clip = clipCorrente();

    quantizza.setVisible (clip != nullptr);
    titolo.setText (clip != nullptr ? clip->getName() : juce::String ("Seleziona una clip MIDI nelle tracce, o fai doppio clic in uno spazio vuoto per crearne una"),
                    juce::dontSendNotification);

    if (clip != nullptr)
    {
        battitiClip = juce::jmax (0.25, clip->getLengthInBeats().inBeats());

        for (auto* n : clip->getSequence().getNotes())
            note.push_back ({ n->getNoteNumber(), n->getStartBeat().inBeats(), n->getLengthBeats().inBeats(), n->getVelocity() });
    }

    repaint();
}

juce::Rectangle<int> PannelloNote::areaNote() const   { return getLocalBounds().withTrimmedTop (altezzaBarra).withTrimmedLeft (larghezzaTasti); }

int PannelloNote::xDaBattito (double b) const
{
    auto a = areaNote();
    return a.getX() + juce::roundToInt (b / battitiClip * a.getWidth());
}

double PannelloNote::battitoDaX (int x) const
{
    auto a = areaNote();
    return (double) (x - a.getX()) / juce::jmax (1, a.getWidth()) * battitiClip;
}

int PannelloNote::yDaNumero (int n) const      { return altezzaBarra + (notaInAlto - n) * altezzaNota; }
int PannelloNote::numeroDaY (int y) const      { return juce::jlimit (0, 127, notaInAlto - (y - altezzaBarra) / altezzaNota); }

int PannelloNote::notaInPunto (juce::Point<int> p) const
{
    for (int i = (int) note.size(); --i >= 0;)
    {
        auto& n = note[(size_t) i];
        auto x = xDaBattito (n.inizio);
        if (juce::Rectangle<int> (x, yDaNumero (n.numero), juce::jmax (4, xDaBattito (n.inizio + n.durata) - x), altezzaNota).contains (p))
            return i;
    }

    return -1;
}

void PannelloNote::resized()
{
    auto barra = getLocalBounds().withHeight (altezzaBarra).reduced (10, 6);
    quantizza.setBounds (barra.removeFromRight (130));
    titolo.setBounds (barra);
}

void PannelloNote::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);

    if (clipCorrente() == nullptr)
        return;

    auto area = areaNote();

    // Righe dei tasti
    for (int n = notaInAlto; yDaNumero (n) < getHeight() && n >= 0; --n)
    {
        auto y = yDaNumero (n);
        auto nera = juce::MidiMessage::isMidiNoteBlack (n);

        g.setColour (nera ? colori::fondo : colori::superficie);
        g.fillRect (area.getX(), y, area.getWidth(), altezzaNota);
        g.setColour (colori::linea);
        g.fillRect (area.getX(), y + altezzaNota - 1, area.getWidth(), 1);

        g.setColour (nera ? colori::fondo : colori::superficie.brighter (0.08f));
        g.fillRect (0, y, larghezzaTasti, altezzaNota);

        if (n % 12 == 0)
        {
            g.setColour (colori::secondario);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (juce::MidiMessage::getMidiNoteName (n, true, true, 4), 2, y, larghezzaTasti - 6, altezzaNota, juce::Justification::centredRight);
        }
    }

    // Griglia: una linea per battito, più chiara ogni battuta di quattro.
    for (int b = 0; b <= (int) battitiClip; ++b)
    {
        g.setColour (b % 4 == 0 ? colori::secondario.withAlpha (0.5f) : colori::linea.brighter (0.15f));
        g.fillRect (xDaBattito (b), altezzaBarra, 1, getHeight() - altezzaBarra);
    }

    for (auto& n : note)
    {
        auto x = xDaBattito (n.inizio);
        auto r = juce::Rectangle<int> (x, yDaNumero (n.numero) + 1, juce::jmax (4, xDaBattito (n.inizio + n.durata) - x), altezzaNota - 2);

        if (r.getBottom() > altezzaBarra)
        {
            g.setColour (colori::accento.withAlpha (0.45f + 0.55f * (float) n.velocita / 127.0f));
            g.fillRoundedRectangle (r.toFloat(), 1.5f);
        }
    }
}

void PannelloNote::mouseMove (const juce::MouseEvent& e)
{
    auto i = notaInPunto (e.getPosition());
    setMouseCursor (i >= 0 && e.x > xDaBattito (note[(size_t) i].inizio + note[(size_t) i].durata) - 6
                        ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void PannelloNote::mouseDown (const juce::MouseEvent& e)
{
    if (clipCorrente() == nullptr || e.y < altezzaBarra || e.x < larghezzaTasti)
        return;

    modificato = false;
    notaAttiva = notaInPunto (e.getPosition());

    if (notaAttiva >= 0 && e.mods.isPopupMenu())
    {
        note.erase (note.begin() + notaAttiva);
        notaAttiva = -1;
        scriviNote();
        return;
    }

    if (e.mods.isPopupMenu())
        return;

    // Clic nel vuoto: una nota nuova lunga un battito, subito trascinabile.
    if (notaAttiva < 0)
    {
        auto inizio = juce::jmax (0.0, std::floor (battitoDaX (e.x) / griglia) * griglia);
        note.push_back ({ numeroDaY (e.y), inizio, 1.0, 100 });
        notaAttiva = (int) note.size() - 1;
        modificato = true;
        gesto = Gesto::sposta;
        presa = battitoDaX (e.x) - inizio;
        repaint();
        return;
    }

    auto& n = note[(size_t) notaAttiva];
    presa = battitoDaX (e.x) - n.inizio;
    gesto = e.x > xDaBattito (n.inizio + n.durata) - 6 ? Gesto::durata : Gesto::sposta;
}

void PannelloNote::mouseDrag (const juce::MouseEvent& e)
{
    if (gesto == Gesto::niente || notaAttiva < 0)
        return;

    auto& n = note[(size_t) notaAttiva];

    if (gesto == Gesto::sposta)
    {
        n.inizio = juce::jmax (0.0, std::round ((battitoDaX (e.x) - presa) / griglia) * griglia);
        n.numero = numeroDaY (e.y);
    }
    else
    {
        n.durata = juce::jmax (griglia, std::round ((battitoDaX (e.x) - n.inizio) / griglia) * griglia);
    }

    modificato = true;
    repaint();
}

void PannelloNote::mouseUp (const juce::MouseEvent&)
{
    gesto = Gesto::niente;

    if (modificato)
        scriviNote();

    modificato = false;
}

void PannelloNote::scriviNote()
{
    auto a = argomenti();
    if (! a.is_object())
        return;

    json elenco = json::array();
    for (auto& n : note)
        elenco.push_back ({ { "nota", n.numero }, { "inizio", n.inizio }, { "durata", n.durata }, { "velocita", n.velocita } });

    a["note"] = elenco;
    a["sostituisci"] = true;
    contesto.esegui ("midi_note_scrivi", a);
}

void PannelloNote::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    notaInAlto = juce::jlimit (12, 127, notaInAlto + (w.deltaY > 0 ? 3 : -3));
    repaint();
}

//==============================================================================
// Tastiera: col mouse (più in basso sul tasto, più forte) o coi tasti del computer quando ha il fuoco.
PannelloTastiera::PannelloTastiera (ContestoUi& c) : contesto (c)
{
    titolo.setColour (juce::Label::textColourId, colori::testo);
    addAndMakeVisible (titolo);

    for (auto* b : { &giu, &su })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }
    giu.onClick = [this] { cambiaOttava (-1); };
    su.onClick  = [this] { cambiaOttava (1); };

    tastiera.setOctaveForMiddleC (4);   // 60 = Do4, come nel resto di Essenza
    tastiera.setVelocity (0.8f, true);
    tastiera.setScrollButtonsVisible (true);
    tastiera.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, colori::testo);
    tastiera.setColour (juce::MidiKeyboardComponent::blackNoteColourId, colori::fondo);
    tastiera.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, colori::linea);
    tastiera.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colori::accento.withAlpha (0.25f));
    tastiera.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colori::accento);
    tastiera.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    tastiera.setColour (juce::MidiKeyboardComponent::textLabelColourId, colori::fondo);
    tastiera.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, colori::superficie);
    tastiera.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, colori::testo);
    addAndMakeVisible (tastiera);

    cambiaOttava (0);
    stato.addListener (this);
}

PannelloTastiera::~PannelloTastiera()
{
    stato.removeListener (this);
}

void PannelloTastiera::cambiaOttava (int passo)
{
    ottava = juce::jlimit (0, 8, ottava + passo);
    tastiera.setKeyPressBaseOctave (ottava + 1);   // per JUCE l'ottava 5 parte dal 60
    tastiera.setLowestVisibleKey ((ottava + 1) * 12 - 12);
    aggiorna();
}

void PannelloTastiera::aggiorna()
{
    auto* traccia = contesto.sessione.selezionata();
    auto tracce = te::getAudioTracks (contesto.sessione.edit());

    // Cambiando traccia una nota tenuta resterebbe accesa su quella di prima.
    auto id = traccia != nullptr ? traccia->itemID : te::EditItemID();
    if (id != ultimaTraccia)
    {
        stato.allNotesOff (0);
        ultimaTraccia = id;
    }

    juce::String testo;

    if (traccia == nullptr)
        testo = "Seleziona una traccia: la tastiera suona su quella";
    else
    {
        auto strumento = false;
        for (auto* p : traccia->pluginList.getPlugins())
            strumento = strumento || p->isSynth();

        testo << "Suona su " << (tracce.indexOf (traccia) + 1) << " " << traccia->getName();
        testo << (strumento ? juce::String() : juce::String ("  -  senza strumento non si sente: mettine uno dalla scheda Plugin"));
    }

    testo << "   |   tasti del computer dal Do" << ottava << ", A S D F...";
    titolo.setText (testo, juce::dontSendNotification);
}

void PannelloTastiera::visibilityChanged()
{
    // Una scheda nascosta non riceve più il rilascio dei tasti.
    if (! isShowing())
        stato.allNotesOff (0);
}

void PannelloTastiera::handleNoteOn (juce::MidiKeyboardState*, int canale, int nota, float velocita)
{
    manda (juce::MidiMessage::noteOn (canale, nota, velocita));
}

void PannelloTastiera::handleNoteOff (juce::MidiKeyboardState*, int canale, int nota, float velocita)
{
    manda (juce::MidiMessage::noteOff (canale, nota, velocita));
}

void PannelloTastiera::manda (const juce::MidiMessage& m)
{
    for (auto& d : contesto.sessione.engine.getDeviceManager().getMidiInDevices())
        if (d->getDeviceType() == te::InputDevice::virtualMidiDevice && d->getName() == nomeTastieraSchermo)
        {
            if (d->isEnabled())
                d->handleIncomingMidiMessage (m, d->getMPESourceID());
            return;
        }

    if (contesto.avvisa)
        contesto.avvisa ("La tastiera a schermo non c'è tra gli ingressi del motore: riavvia Essenza");
}

void PannelloTastiera::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto barra = r.removeFromTop (28);
    su.setBounds (barra.removeFromRight (90));
    barra.removeFromRight (6);
    giu.setBounds (barra.removeFromRight (90));
    titolo.setBounds (barra);

    r.removeFromTop (6);
    tastiera.setKeyWidth (juce::jlimit (16.0f, 34.0f, r.getHeight() / 4.5f));
    tastiera.setBounds (r);
}

void PannelloTastiera::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
}

//==============================================================================
// Plugin: la catena della traccia selezionata o del master, e la ricerca per aggiungerne.
class PannelloPlugin::Riga : public juce::Component
{
public:
    Riga (ContestoUi& c, const json& dove_, int numero_, const json& stato) : contesto (c), dove (dove_), numero (numero_)
    {
        nome.setText (daUtf8 (stato.value ("nome", std::string())), juce::dontSendNotification);
        nome.setColour (juce::Label::textColourId, stato.contains ("errore") ? juce::Colour (0xffe0533a) : colori::testo);
        addAndMakeVisible (nome);

        attivo.setClickingTogglesState (false);
        attivo.setToggleState (stato.value ("attivo", true), juce::dontSendNotification);
        finestra.setToggleState (stato.value ("finestra_aperta", false), juce::dontSendNotification);

        for (auto* b : { &attivo, &finestra, &rimuovi })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }

        attivo.onClick = [this]
        {
            contesto.esegui ("plugin_imposta", { { "traccia", dove }, { "plugin", numero }, { "attivo", ! attivo.getToggleState() } });
        };
        finestra.onClick = [this]
        {
            contesto.esegui ("plugin_finestra", { { "traccia", dove }, { "plugin", numero }, { "azione", "alterna" } });
        };
        rimuovi.onClick = [this]
        {
            // Si elimina questa stessa riga: l'esecuzione va fuori dal clic.
            auto n = numero;
            auto* ctx = &contesto;
            juce::MessageManager::callAsync ([ctx, d = dove, n] { ctx->esegui ("plugin_rimuovi", { { "traccia", d }, { "plugin", n } }); });
        };
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (0, 2);
        rimuovi.setBounds (r.removeFromRight (36));
        r.removeFromRight (4);
        finestra.setBounds (r.removeFromRight (80));
        r.removeFromRight (4);
        attivo.setBounds (r.removeFromRight (66));
        nome.setBounds (r);
    }

private:
    ContestoUi& contesto;
    const json dove;      // "selezionata" oppure "master"
    const int numero;
    juce::Label nome;
    juce::TextButton attivo { "Attivo" }, finestra { "Finestra" }, rimuovi { "X" };
};

namespace
{
    // Le categorie VST3 ("Fx|Dynamics") dette in italiano. Quelle non previste restano come sono.
    juce::String nomeCategoria (const std::string& grezza)
    {
        juce::StringArray parti;
        parti.addTokens (daUtf8 (grezza), "|", "");

        if (parti.size() < 2)
            return "Altri";

        static const std::map<juce::String, juce::String> nomi {
            { "Dynamics", "Dinamica" }, { "EQ", "Equalizzatori" }, { "Distortion", "Saturazione e distorsione" },
            { "Delay", "Delay" }, { "Modulation", "Modulazione" }, { "Reverb", "Riverberi" }, { "Analyzer", "Analisi" },
            { "Channel Strip", "Channel strip" }, { "Spatial", "Spazio stereo" }, { "Surround", "Surround" },
            { "Drum", "Batteria" }, { "Filter", "Filtri" }, { "Tools", "Utilità"_u }, { "Generator", "Generatori" },
            { "Mastering", "Mastering" }, { "Pitch Shift", "Intonazione" }, { "Restoration", "Restauro" },
            { "Synth", "Sintetizzatori" }, { "Instrument Synth", "Sintetizzatori" }, { "Sampler", "Campionatori" },
            { "Piano", "Pianoforti" }, { "External", "Esterni" },
        };

        auto n = nomi.find (parti[1]);
        return n != nomi.end() ? n->second : parti[1];
    }

    void stileMenu (juce::ComboBox& c)
    {
        c.setColour (juce::ComboBox::backgroundColourId, colori::superficie);
        c.setColour (juce::ComboBox::textColourId, colori::testo);
        c.setColour (juce::ComboBox::outlineColourId, colori::linea);
        c.setColour (juce::ComboBox::arrowColourId, colori::secondario);
        c.setWantsKeyboardFocus (false);
    }
}

PannelloPlugin::PannelloPlugin (ContestoUi& c) : contesto (c)
{
    titolo.setColour (juce::Label::textColourId, colori::secondario);
    addAndMakeVisible (titolo);

    for (auto* b : { &sceltaTraccia, &sceltaMaster })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    sceltaTraccia.onClick = [this] { contesto.catenaMaster = false; aggiorna(); };
    sceltaMaster.onClick = [this] { contesto.catenaMaster = true; aggiorna(); };

    for (int i = 0; i < 4; ++i)
    {
        schede[i].setWantsKeyboardFocus (false);
        schede[i].onClick = [this, i] { scegliScheda (i); };
        addAndMakeVisible (schede[i]);
    }

    ricerca.setTextToShowWhenEmpty ("Cerca per nome", colori::secondario);
    ricerca.setColour (juce::TextEditor::backgroundColourId, colori::superficie);
    ricerca.setColour (juce::TextEditor::textColourId, colori::testo);
    ricerca.setColour (juce::TextEditor::outlineColourId, colori::linea);
    ricerca.setColour (juce::TextEditor::focusedOutlineColourId, colori::accento);
    ricerca.onTextChange = [this] { filtra(); };
    ricerca.onReturnKey = [this] { inserisci (juce::jmax (0, risultati.getSelectedRow())); };
    addAndMakeVisible (ricerca);

    for (auto* m : { &categoria, &produttore })
    {
        stileMenu (*m);
        m->onChange = [this] { filtra(); };
        addAndMakeVisible (m);
    }

    risultati.setModel (this);
    risultati.setRowHeight (26);
    risultati.setColour (juce::ListBox::backgroundColourId, colori::fondo);
    risultati.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, colori::linea.brighter (0.5f));
    addAndMakeVisible (risultati);

    suggerimento.setColour (juce::Label::textColourId, colori::secondario);
    suggerimento.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (suggerimento);

    inserisciPulsante.setWantsKeyboardFocus (false);
    inserisciPulsante.onClick = [this] { inserisci (risultati.getSelectedRow()); };
    addAndMakeVisible (inserisciPulsante);

    // Senza AI la ricerca dei plugin si lancia da qui. Gira in sottofondo: l'elenco si ricarica da sé quando cambia.
    cercaPulsante.setWantsKeyboardFocus (false);
    cercaPulsante.onClick = [this]
    {
        auto r = contesto.esegui ("plugin_scansiona");
        if (r.is_object())
            suggerimento.setText ("Ricerca dei plugin in corso: l'elenco si aggiorna da solo quando finisce.", juce::dontSendNotification);
    };
    addAndMakeVisible (cercaPulsante);

    caricaElenco();
    scegliScheda (scheda);
}

// Tutti i plugin noti, una volta: i filtri lavorano qui, senza chiedere di nuovo al motore a ogni tasto.
void PannelloPlugin::caricaElenco()
{
    elenco = json::array();

    try
    {
        elenco = contesto.registro.trova ("plugin_elenca")->esegui ({ { "tutti", true }, { "limite", 5000 } }).value ("plugin", json::array());
    }
    catch (const std::exception&)
    {
        // Nessun plugin noto: resta vuoto e il suggerimento lo dice.
    }
}

void PannelloPlugin::scegliScheda (int nuova)
{
    scheda = nuova;

    for (int i = 0; i < 4; ++i)
        schede[i].setToggleState (i == scheda, juce::dontSendNotification);

    riempiFiltri();
    filtra();
}

// Categorie e produttori della scheda scelta, con quanti plugin hanno. Si tiene la scelta di prima se c'è ancora.
void PannelloPlugin::riempiFiltri()
{
    auto categoriaPrima = categoria.getText(), produttorePrima = produttore.getText();
    std::map<juce::String, int> categorie, produttori;
    int quanti = 0;

    for (auto& p : elenco)
    {
        auto tipo = p.value ("tipo", std::string());

        if ((scheda == preferiti && ! p.value ("preferito", false)) || (scheda == strumenti && tipo != "strumento")
             || (scheda == effetti && tipo != "effetto"))
            continue;

        ++categorie[nomeCategoria (p.value ("categoria", std::string()))];
        ++produttori[daUtf8 (p.value ("produttore", std::string()))];
        ++quanti;
    }

    auto riempi = [] (juce::ComboBox& menu, const juce::String& tutte, const std::map<juce::String, int>& voci, int totale, const juce::String& prima)
    {
        menu.clear (juce::dontSendNotification);
        menu.addItem (tutte + " (" + juce::String (totale) + ")", 1);

        int id = 2;
        for (auto& [nome, n] : voci)
            menu.addItem (nome + " (" + juce::String (n) + ")", id++);

        menu.setSelectedId (1, juce::dontSendNotification);

        // La stessa voce di prima, anche se il conteggio è cambiato.
        auto nomePrima = prima.upToLastOccurrenceOf (" (", false, false);
        for (int i = 1; i < menu.getNumItems(); ++i)
            if (menu.getItemText (i).upToLastOccurrenceOf (" (", false, false) == nomePrima)
                menu.setSelectedItemIndex (i, juce::dontSendNotification);
    };

    riempi (categoria, "Tutte le categorie", categorie, quanti, categoriaPrima);
    riempi (produttore, "Tutti i produttori", produttori, quanti, produttorePrima);
}

void PannelloPlugin::filtra()
{
    auto testoCategoria = categoria.getSelectedId() > 1 ? categoria.getText().upToLastOccurrenceOf (" (", false, false) : juce::String();
    auto testoProduttore = produttore.getSelectedId() > 1 ? produttore.getText().upToLastOccurrenceOf (" (", false, false) : juce::String();

    juce::StringArray parole;
    parole.addTokens (ricerca.getText().trim(), " ", "");
    parole.removeEmptyStrings();

    trovati = json::array();

    for (auto& p : elenco)
    {
        auto tipo = p.value ("tipo", std::string());
        auto nomeCat = nomeCategoria (p.value ("categoria", std::string()));
        auto nomeProd = daUtf8 (p.value ("produttore", std::string()));

        if ((scheda == preferiti && ! p.value ("preferito", false)) || (scheda == strumenti && tipo != "strumento")
             || (scheda == effetti && tipo != "effetto"))
            continue;

        if ((testoCategoria.isNotEmpty() && nomeCat != testoCategoria) || (testoProduttore.isNotEmpty() && nomeProd != testoProduttore))
            continue;

        auto testo = daUtf8 (p.value ("nome", std::string())) + " " + nomeProd + " " + nomeCat;
        auto passa = true;

        for (auto& parola : parole)
            passa = passa && testo.containsIgnoreCase (parola);

        if (passa)
            trovati.push_back (p);
    }

    risultati.updateContent();
    risultati.deselectAllRows();
    risultati.repaint();

    auto dove = contesto.catenaMaster ? juce::String ("master") : juce::String ("traccia selezionata");

    if (elenco.empty())
        suggerimento.setText ("Nessun plugin conosciuto: clicca «Cerca plugin»."_u, juce::dontSendNotification);
    else if (trovati.empty() && scheda == preferiti)
        suggerimento.setText ("Nessun preferito qui: clicca la stella accanto a un plugin per aggiungerlo.", juce::dontSendNotification);
    else
        suggerimento.setText (juce::String ((int) trovati.size()) + " plugin  ·  doppio clic per metterlo sulla "_u + dove
                                  + "  ·  la stella lo mette tra i preferiti"_u, juce::dontSendNotification);
}

void PannelloPlugin::aggiorna()
{
    auto* traccia = contesto.sessione.selezionata();
    righe.clear();

    // Scegliere un'altra traccia riporta la scheda sulla sua catena.
    auto idTraccia = traccia != nullptr ? traccia->itemID : te::EditItemID();
    if (idTraccia != ultimaTraccia)
        contesto.catenaMaster = false;

    ultimaTraccia = idTraccia;

    sceltaTraccia.setToggleState (! contesto.catenaMaster, juce::dontSendNotification);
    sceltaMaster.setToggleState (contesto.catenaMaster, juce::dontSendNotification);

    auto stato = contesto.registro.trova ("stato")->esegui (json::object());
    int n = 1;

    // Un'altra traccia (o il master) apre la scheda che le serve: lo strumento a una traccia che non ce l'ha, gli effetti alle altre.
    if (idTraccia != ultimaTracciaScheda || contesto.catenaMaster != ultimoMaster)
    {
        ultimaTracciaScheda = idTraccia;
        ultimoMaster = contesto.catenaMaster;

        auto voglioStrumento = false;

        if (! contesto.catenaMaster && traccia != nullptr)
        {
            auto& t = stato["tracce"][(size_t) stato.value ("traccia_selezionata", 1) - 1];
            auto tipo = t.value ("tipo", std::string());
            auto haStrumento = false;

            for (auto& p : t["plugin"])
                haStrumento = haStrumento || p.value ("tipo", std::string()) == "strumento";

            voglioStrumento = (tipo == "libera" || tipo == "midi") && ! haStrumento;
        }

        if (elenco.empty())
            caricaElenco();

        scegliScheda (voglioStrumento ? strumenti : effetti);
    }

    if (contesto.catenaMaster)
    {
        titolo.setText ("Catena del master", juce::dontSendNotification);

        for (auto& p : stato["master"]["plugin"])
            addAndMakeVisible (righe.add (new Riga (contesto, "master", n++, p)));
    }
    else if (traccia != nullptr)
    {
        titolo.setText ("Catena di " + traccia->getName(), juce::dontSendNotification);

        for (auto& p : stato["tracce"][(size_t) stato.value ("traccia_selezionata", 1) - 1]["plugin"])
            addAndMakeVisible (righe.add (new Riga (contesto, "selezionata", n++, p)));
    }

    // Una scansione appena finita porta plugin nuovi.
    if ((int) elenco.size() != contesto.sessione.engine.getPluginManager().knownPluginList.getNumTypes())
    {
        caricaElenco();
        scegliScheda (scheda);
    }

    resized();
    repaint();
}

void PannelloPlugin::inserisci (int riga)
{
    if (riga < 0 || riga >= (int) trovati.size())
        return;

    contesto.esegui ("plugin_inserisci", { { "traccia", contesto.catenaMaster ? "master" : "selezionata" }, { "plugin", trovati[(size_t) riga]["nome"] } });
}

int PannelloPlugin::getNumRows()    { return (int) trovati.size(); }

void PannelloPlugin::paintListBoxItem (int riga, juce::Graphics& g, int larghezza, int altezza, bool selezionata)
{
    if (riga < 0 || riga >= (int) trovati.size())
        return;

    auto& p = trovati[(size_t) riga];
    auto preferito = p.value ("preferito", false);

    if (selezionata)
    {
        g.setColour (colori::superficie.brighter (0.1f));
        g.fillRect (0, 0, larghezza, altezza);
    }

    // La stella: piena e d'oro per i preferiti, vuota e grigia per gli altri. Si clicca.
    g.setFont (juce::FontOptions (16.0f));
    g.setColour (preferito ? colori::accento : colori::linea.brighter (0.4f));
    g.drawText (preferito ? "\xe2\x98\x85"_u : "\xe2\x98\x86"_u, 4, 0, 24, altezza, juce::Justification::centred);

    g.setFont (juce::FontOptions (13.0f));
    g.setColour (colori::testo);
    g.drawText (daUtf8 (p.value ("nome", std::string())), 32, 0, larghezza / 2 - 32, altezza, juce::Justification::centredLeft, true);

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (nomeCategoria (p.value ("categoria", std::string())) + "  ·  " + daUtf8 (p.value ("produttore", std::string())),
                larghezza / 2 + 8, 0, larghezza / 2 - 16, altezza, juce::Justification::centredLeft, true);
}

void PannelloPlugin::listBoxItemClicked (int riga, const juce::MouseEvent& e)
{
    if (riga < 0 || riga >= (int) trovati.size() || e.x > 30)
        return;

    auto& p = trovati[(size_t) riga];
    auto nome = p.value ("nome", std::string());
    auto preferito = ! p.value ("preferito", false);

    if (contesto.esegui ("plugin_preferito", { { "plugin", nome }, { "preferito", preferito } }).is_null())
        return;

    for (auto& voce : elenco)
        if (voce.value ("nome", std::string()) == nome)
            voce["preferito"] = preferito;

    // Nella scheda Preferiti una stella spenta fa sparire la riga; altrove la lista resta ferma.
    p["preferito"] = preferito;
    if (scheda == preferiti)
    {
        riempiFiltri();
        filtra();
    }
    else
    {
        risultati.repaintRow (riga);
    }
}

void PannelloPlugin::listBoxItemDoubleClicked (int riga, const juce::MouseEvent& e)
{
    if (e.x > 30)
        inserisci (riga);
}

void PannelloPlugin::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);
    g.setColour (colori::linea);
    g.fillRect (getWidth() / 2, 8, 1, getHeight() - 16);
}

void PannelloPlugin::resized()
{
    auto r = getLocalBounds().reduced (12, 8);

    auto sinistra = r.removeFromLeft (r.getWidth() / 2 - 12);
    r.removeFromLeft (24);

    auto testa = sinistra.removeFromTop (26);
    sceltaMaster.setBounds (testa.removeFromRight (66));
    testa.removeFromRight (4);
    sceltaTraccia.setBounds (testa.removeFromRight (66));
    titolo.setBounds (testa);
    sinistra.removeFromTop (4);

    for (auto* riga : righe)
        riga->setBounds (sinistra.removeFromTop (34));

    auto barraSchede = r.removeFromTop (26);
    for (auto& s : schede)
    {
        s.setBounds (barraSchede.removeFromLeft (82));
        barraSchede.removeFromLeft (4);
    }

    r.removeFromTop (6);
    auto filtri = r.removeFromTop (28);
    auto terzo = (filtri.getWidth() - 12) / 3;
    ricerca.setBounds (filtri.removeFromLeft (terzo));
    filtri.removeFromLeft (6);
    categoria.setBounds (filtri.removeFromLeft (terzo));
    filtri.removeFromLeft (6);
    produttore.setBounds (filtri);

    auto piede = r.removeFromBottom (28);
    inserisciPulsante.setBounds (piede.removeFromRight (90));
    piede.removeFromRight (6);
    cercaPulsante.setBounds (piede.removeFromRight (110));
    piede.removeFromRight (6);
    suggerimento.setBounds (piede);

    r.removeFromTop (6);
    r.removeFromBottom (6);
    risultati.setBounds (r);
}
