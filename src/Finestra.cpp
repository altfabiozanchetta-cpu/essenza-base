#include "Finestra.h"
#include "Sessione.h"
#include "mcp/ServerMcp.h"
#include "plugin/ScansionePlugin.h"
#include "comandi/Aiuti.h"
#include "ui/VistaTracce.h"
#include "ui/Pannelli.h"
#include "ui/FinestraTracce.h"

// I letterali con caratteri non ASCII passano da qui: il sorgente è UTF-8 (compilato con /utf-8).
static juce::String operator""_u (const char* s, size_t n)    { return juce::String::fromUTF8 (s, (int) n); }

namespace
{
    constexpr int altezzaBarra = 56, altezzaStato = 26, altezzaPannello = 300;
}

//==============================================================================
StileZen::StileZen()
{
    setColour (juce::ResizableWindow::backgroundColourId, colori::fondo);
    setColour (juce::DocumentWindow::backgroundColourId, colori::fondo);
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
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colori::accento);
    setColour (juce::PopupMenu::highlightedTextColourId, colori::fondo);
    setColour (juce::ListBox::backgroundColourId, colori::superficie);
    setColour (juce::ListBox::textColourId, colori::testo);
    setColour (juce::ToggleButton::textColourId, colori::testo);
    setColour (juce::ToggleButton::tickColourId, colori::accento);
    setColour (juce::ToggleButton::tickDisabledColourId, colori::secondario);
    setColour (juce::TabbedComponent::backgroundColourId, colori::fondo);
    setColour (juce::TabbedComponent::outlineColourId, colori::linea);
    setColour (juce::TabbedButtonBar::tabTextColourId, colori::secondario);
    setColour (juce::TabbedButtonBar::frontTextColourId, colori::chiaro);
    setColour (juce::AlertWindow::backgroundColourId, colori::superficie);
    setColour (juce::AlertWindow::textColourId, colori::testo);
    setColour (juce::AlertWindow::outlineColourId, colori::linea);
}

void StileZen::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool sopra, bool premuto)
{
    auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    auto colore = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : colori::superficie;

    if (premuto)     colore = colore.brighter (0.15f);
    else if (sopra)  colore = colore.brighter (0.07f);

    g.setColour (colore);
    g.fillRoundedRectangle (area, 3.0f);
}

void StileZen::drawTabButton (juce::TabBarButton& b, juce::Graphics& g, bool sopra, bool)
{
    auto davanti = b.isFrontTab();
    auto r = b.getLocalBounds();

    g.setColour (davanti ? colori::chiaro : (sopra ? colori::testo : colori::secondario));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);

    if (davanti)
    {
        g.setColour (colori::accento);
        g.fillRect (r.removeFromBottom (2));
    }
}

void StileZen::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    auto cx = x + w / 2;
    g.setColour (colori::fondo);
    g.fillRect (cx - 2, y, 4, h);

    g.setColour (colori::testo);
    g.fillRoundedRectangle ((float) cx - 11.0f, pos - 6.0f, 22.0f, 12.0f, 2.0f);
}

//==============================================================================
Finestra::Finestra (te::Engine& e, Sessione& s, ServerMcp& m, ScansionePlugin& p, Registro& r)
    : engine (e), sessione (s), mcp (m), scansione (p), dispositivi (e.getDeviceManager().deviceManager)
{
    scegliAsioAlPrimoAvvio();

    riavvolgi.setButtonText ("|◀"_u);
    play.setButtonText ("▶"_u);
    stop.setButtonText ("■"_u);

    contesto.reset (new ContestoUi { s, r });
    contesto->avvisa = [this] (const juce::String& testo)
    {
        if (avviso != testo)
        {
            avviso = testo;
            repaint();
        }
    };
    contesto->apriNote = [this] { schede.setCurrentTabIndex (1); };
    contesto->apriPlugin = [this] { schede.setCurrentTabIndex (2); };

    vista = std::make_unique<VistaTracce> (*contesto);
    mixer = std::make_unique<PannelloMixer> (*contesto);
    pannelloNote = std::make_unique<PannelloNote> (*contesto);
    pannelloPlugin = std::make_unique<PannelloPlugin> (*contesto);
    pannelloTastiera = std::make_unique<PannelloTastiera> (*contesto);

    addAndMakeVisible (*vista);

    schede.setTabBarDepth (34);
    schede.setOutline (0);
    schede.addTab ("Mixer", colori::fondo, mixer.get(), false);
    schede.addTab ("Note", colori::fondo, pannelloNote.get(), false);
    schede.addTab ("Plugin", colori::fondo, pannelloPlugin.get(), false);
    schede.addTab ("Tastiera", colori::fondo, pannelloTastiera.get(), false);
    addAndMakeVisible (schede);

    auto collega = [this] (juce::Button& b, std::function<void()> azione)
    {
        b.setWantsKeyboardFocus (false);
        b.onClick = std::move (azione);
        addAndMakeVisible (b);
    };

    collega (riavvolgi, [this] { contesto->esegui ("trasporto", { { "azione", "inizio" } }); });
    collega (play,      [this] { contesto->esegui ("trasporto", { { "azione", "alterna" } }); });
    collega (stop,      [this] { contesto->esegui ("trasporto", { { "azione", "stop" } }); });
    collega (registra,  [this] { contesto->esegui ("registra", { { "azione", "alterna" } }); });
    registra.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0533a));
    collega (loop,      [this] { contesto->esegui ("trasporto", { { "loop", "alterna" } }); });
    loop.setTooltip ("Loop: la zona scelta sul righello, o il brano intero (L)");
    collega (base,      [this] { contesto->esegui ("registra_base", { { "suona", "alterna" } }); });
    collega (click,     [this] { contesto->esegui ("metronomo", { { "attivo", "alterna" } }); });
    collega (preroll,   [this] { menuPreroll(); });
    collega (midiClock, [this] { menuClock(); });
    collega (nuovo,     [this]
    {
        if (confermaUscitaDalProgetto())
            contesto->esegui ("progetto_nuovo", { { "scarta", true } });
    });
    collega (apri,      [this] { apriProgetto(); });
    collega (salva,     [this] { contesto->esegui ("progetto_salva"); });
    collega (salvaCome, [this] { salvaConNome(); });
    collega (importa,   [this] { importaAudio(); });
    collega (esporta,   [this] { esportaMix(); });
    collega (audio,     [this] { apriImpostazioniAudio(); });
    collega (aggiungi,  [this] { contesto->esegui ("traccia_aggiungi"); });
    contesto->apriTracce = [this] { apriTracce(); };
    sessione.finestraTracce = [this] (bool apri)
    {
        if (apri)
            apriTracce();
        else
            finestraTracce.reset();
    };

    bpm.setEditable (false, true);
    bpm.setJustificationType (juce::Justification::centredRight);
    bpm.setColour (juce::Label::textWhenEditingColourId, colori::chiaro);
    bpm.onTextChange = [this]
    {
        auto valore = bpm.getText().retainCharacters ("0123456789.,").replaceCharacter (',', '.').getDoubleValue();
        contesto->esegui ("tempo_imposta", { { "bpm", valore } });
        aggiornaTesti();
    };
    addAndMakeVisible (bpm);

    metro.setEditable (false, true);
    metro.setColour (juce::Label::textWhenEditingColourId, colori::chiaro);
    metro.onTextChange = [this]
    {
        contesto->esegui ("tempo_imposta", { { "metro", utf8 (metro.getText().trim()) } });
        aggiornaTesti();
    };
    addAndMakeVisible (metro);

    dispositivi.addChangeListener (this);
    sessione.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (30);

    setWantsKeyboardFocus (true);
    setSize (1280, 800);
}

Finestra::~Finestra()
{
    sessione.finestraTracce = nullptr;
    sessione.removeChangeListener (this);
    dispositivi.removeChangeListener (this);
    schede.clearTabs();
}

// Se non c'è ancora una configurazione salvata: il driver ASIO di una scheda audio, se c'è, altrimenti l'audio di Windows
// che JUCE sceglie da sé. I driver ASIO generici (quello di Steinberg, ASIO4ALL, FlexASIO) si scelgono solo a mano:
// possono prendersi la scheda e lasciare muto il resto del PC.
void Finestra::scegliAsioAlPrimoAvvio()
{
    if (engine.getPropertyStorage().getXmlProperty (te::SettingID::audio_device_setup) != nullptr)
        return;

    for (auto* tipo : dispositivi.getAvailableDeviceTypes())
    {
        if (tipo->getTypeName() != "ASIO")
            continue;

        tipo->scanForDevices();
        juce::String nome;

        for (auto& n : tipo->getDeviceNames())
            if (nome.isEmpty() && ! n.containsIgnoreCase ("Generic") && ! n.containsIgnoreCase ("ASIO4ALL") && ! n.containsIgnoreCase ("FlexASIO"))
                nome = n;

        if (nome.isEmpty())
            return;

        auto tipoPrima = dispositivi.getCurrentAudioDeviceType();
        auto setupPrima = dispositivi.getAudioDeviceSetup();

        dispositivi.setCurrentAudioDeviceType ("ASIO", true);
        auto setup = dispositivi.getAudioDeviceSetup();
        setup.outputDeviceName = nome;
        setup.inputDeviceName = nome;
        setup.sampleRate = 48000.0;
        setup.bufferSize = 256;

        // Se la scheda non si apre si torna all'audio di Windows: meglio un po' di latenza che il silenzio.
        if (dispositivi.setAudioDeviceSetup (setup, true).isNotEmpty() || dispositivi.getCurrentAudioDevice() == nullptr)
        {
            dispositivi.setCurrentAudioDeviceType (tipoPrima, true);
            dispositivi.setAudioDeviceSetup (setupPrima, true);
        }
        return;
    }
}

void Finestra::apriImpostazioniAudio()
{
    auto* selettore = new juce::AudioDeviceSelectorComponent (dispositivi, 0, 64, 0, 64, true, true, true, false);
    selettore->setSize (480, 520);

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Audio e MIDI";
    o.dialogBackgroundColour = colori::fondo;
    o.content.setOwned (selettore);
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

void Finestra::apriProgetto()
{
    scelta = std::make_unique<juce::FileChooser> ("Apri un progetto", Sessione::cartellaProgetti(), "*.essenza");
    scelta->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult() != juce::File() && confermaUscitaDalProgetto())
            contesto->esegui ("progetto_apri", { { "percorso", utf8 (c.getResult().getFullPathName()) }, { "scarta", true } });
    });
}

void Finestra::salvaConNome()
{
    auto proposta = sessione.file().existsAsFile() ? sessione.file() : Sessione::cartellaProgetti().getChildFile (sessione.file().getFileName());
    scelta = std::make_unique<juce::FileChooser> ("Salva il progetto con nome", proposta, "*.essenza");
    scelta->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c)
    {
        auto file = c.getResult();
        if (file != juce::File())
            contesto->esegui ("progetto_salva", { { "percorso", utf8 (file.withFileExtension (".essenza").getFullPathName()) } });
    });
}

bool Finestra::confermaUscitaDalProgetto()
{
    if (! sessione.edit().hasChangedSinceSaved())
        return true;

    auto risposta = juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::NoIcon, "Essenza",
                                                           "Salvare le modifiche a " + sessione.file().getFileNameWithoutExtension() + "?",
                                                           "Salva", "Non salvare", "Annulla", this, nullptr);
    if (risposta == 0)
        return false;

    // Se il salvataggio non riesce si resta sul progetto: l'errore è già nella riga di stato.
    return risposta == 2 || ! contesto->esegui ("progetto_salva").is_null();
}

void Finestra::importaAudio()
{
    scelta = std::make_unique<juce::FileChooser> ("Importa un file audio", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    scelta->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult() != juce::File())
            contesto->esegui ("audio_importa", { { "percorso", utf8 (c.getResult().getFullPathName()) },
                                                 { "posizione_s", sessione.edit().getTransport().getPosition().inSeconds() } });
    });
}

void Finestra::menuPreroll()
{
    const juce::StringArray durate { "nessuno", "1 battito", "2 battiti", "1 misura", "2 misure" };
    auto attuale = daUtf8 (nomePreroll (sessione.edit()));

    juce::PopupMenu menu;
    menu.addSectionHeader ("Pre-roll");

    for (int i = 0; i < durate.size(); ++i)
        menu.addItem (i + 1, durate[i], true, durate[i] == attuale);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preroll), [this, durate] (int scelta)
    {
        if (scelta > 0)
            contesto->esegui ("preroll", { { "durata", utf8 (durate[scelta - 1]) } });
    });
}

void Finestra::menuClock()
{
    auto& dm = engine.getDeviceManager();
    juce::StringArray porte;
    juce::Array<bool> attive;

    juce::PopupMenu menu;
    menu.addSectionHeader ("MIDI Clock verso");

    for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
        if (auto* d = dm.getMidiOutDevice (i))
        {
            porte.add (d->getName());
            attive.add (d->isEnabled() && d->isSendingClock());
            menu.addItem (porte.size(), d->isEnabled() ? d->getName() : d->getName() + " (LED)", d->isEnabled(), attive.getLast());
        }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (midiClock), [this, porte, attive] (int scelta)
    {
        if (scelta > 0)
            contesto->esegui ("midi_clock", { { "porta", utf8 (porte[scelta - 1]) }, { "attivo", ! attive[scelta - 1] } });
    });
}

void Finestra::esportaMix()
{
    auto risposta = juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::NoIcon, "Esporta il mix",
                                                           "Secco somma le tracce senza plugin né volumi."_u,
                                                           "Secco", "Con plugin e volumi", "Annulla", this, nullptr);
    if (risposta == 0)
        return;

    auto secco = risposta == 1;
    auto proposta = sessione.file().getSiblingFile (sessione.file().getFileNameWithoutExtension() + " mix.wav");

    scelta = std::make_unique<juce::FileChooser> ("Esporta il mix: WAV, FLAC o MP3", proposta, "*.wav;*.flac;*.mp3");
    scelta->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, secco] (const juce::FileChooser& c)
    {
        if (c.getResult() == juce::File())
            return;

        auto esito = contesto->esegui ("esporta", { { "percorso", utf8 (c.getResult().getFullPathName()) }, { "secco", secco }, { "sovrascrivi", true } });

        if (esito.is_object())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "Esporta il mix",
                                                    daUtf8 (esito["file"].get<std::string>()) + "\nPicco: " + juce::String (esito["picco_db"].get<double>(), 1) + " dB"
                                                        + (esito["tagliato"].get<bool>() ? "  (tagliato)" : ""),
                                                    {}, this);
    });
}

//==============================================================================
void Finestra::changeListenerCallback (juce::ChangeBroadcaster*)
{
    vista->aggiorna();
    mixer->aggiorna();
    pannelloNote->aggiorna();
    pannelloPlugin->aggiorna();
    pannelloTastiera->aggiorna();

    if (finestraTracce != nullptr)
        finestraTracce->aggiorna();

    aggiornaTesti();
}

// Una finestra sola: se è già aperta torna in primo piano.
void Finestra::apriTracce()
{
    if (finestraTracce == nullptr)
        finestraTracce = std::make_unique<FinestraTracce> (*contesto, [this] { finestraTracce.reset(); });

    finestraTracce->toFront (true);
}

void Finestra::aggiornaTesti()
{
    auto& edit = sessione.edit();

    progetto = sessione.file().getFileNameWithoutExtension() + (edit.hasChangedSinceSaved() ? "  ·  non salvato"_u : juce::String());

    if (! bpm.isBeingEdited())
        bpm.setText (juce::String (edit.tempoSequence.getTempo (0)->getBpm(), 1) + " bpm", juce::dontSendNotification);

    if (! metro.isBeingEdited())
        metro.setText (edit.tempoSequence.getTimeSig (0)->getStringTimeSig(), juce::dontSendNotification);

    statoSinistra = {};
    if (auto* d = dispositivi.getCurrentAudioDevice())
        statoSinistra = d->getName() + "  ·  "_u + juce::String (d->getCurrentSampleRate() / 1000.0, 1) + " kHz  ·  "_u
                        + juce::String (d->getCurrentBufferSizeSamples()) + " campioni";
    else
        statoSinistra = "Nessun dispositivo audio";

    auto scan = scansione.stato();
    statoDestra = (mcp.inAscolto() ? "MCP "_u + juce::String (mcp.richiesteServite()) + " richieste" : juce::String ("MCP spento (porta occupata)"))
                  + "  ·  "_u + juce::String (engine.getPluginManager().knownPluginList.getNumTypes()) + " plugin"
                  + (scan.inCorso ? " (scansione " + juce::String (scan.fatti) + "/" + juce::String (scan.totale) + ")" : juce::String())
                  + "  ·  cpu "_u + juce::String (juce::roundToInt (dispositivi.getCpuUsage() * 100.0)) + "%";

    repaint (getLocalBounds().withHeight (altezzaBarra));
    repaint (getLocalBounds().removeFromBottom (altezzaStato));
}

void Finestra::timerCallback()
{
    auto& tr = sessione.edit().getTransport();
    auto s = tr.getPosition().inSeconds();
    auto assoluta = std::abs (s);    // durante il pre-roll si parte da prima di zero
    auto nuova = juce::String::formatted ("%s%02d:%02d.%03d", s < 0.0 ? "-" : "", (int) assoluta / 60, (int) assoluta % 60, (int) (std::fmod (assoluta, 1.0) * 1000.0));

    if (nuova != posizione)
    {
        posizione = nuova;
        repaint (getLocalBounds().withHeight (altezzaBarra));
    }

    play.setToggleState (tr.isPlaying(), juce::dontSendNotification);
    registra.setToggleState (tr.isRecording(), juce::dontSendNotification);
    loop.setToggleState (tr.looping.get(), juce::dontSendNotification);
    base.setToggleState (baseSuona (sessione.edit()), juce::dontSendNotification);
    click.setToggleState (sessione.edit().clickTrackEnabled.get(), juce::dontSendNotification);
    preroll.setToggleState (sessione.edit().getCountInMode() != te::Edit::CountIn::none, juce::dontSendNotification);
    vista->aggiornaCursore();
    mixer->aggiornaLivelli();

    // Il testo di stato (cpu, richieste) non serve trenta volte al secondo.
    if (++conteggioTimer % 15 == 0)
    {
        aggiornaTesti();

        auto clockAttivo = false;
        auto& dm = engine.getDeviceManager();
        for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
            if (auto* d = dm.getMidiOutDevice (i))
                clockAttivo = clockAttivo || (d->isEnabled() && d->isSendingClock());

        midiClock.setToggleState (clockAttivo, juce::dontSendNotification);

        accendiCanaliAudio();
    }
}

// Il motore tiene in Settings.xml quali canali della scheda sono accesi, e un canale spento non suona né registra:
// il 14/11/2026 si sono ritrovati tutti spenti (outEnabled="0", inEnabled="0") e Essenza taceva con la Focusrite aperta.
// Essenza non spegne mai un canale di proposito (come per le porte MIDI in MappeMidi::riattivaIngressi): se ne trova
// uno spento lo riaccende. L'elenco dei canali il motore lo riempie dopo l'apertura della scheda, per questo sta nel timer.
void Finestra::accendiCanaliAudio()
{
    auto& dm = engine.getDeviceManager();
    auto spento = false;

    for (auto* d : dm.getWaveOutputDevices())
        spento = spento || ! d->isEnabled();

    for (auto* d : dm.getWaveInputDevices())
        spento = spento || ! d->isEnabled();

    if (! spento)
        return;

    dm.enableAllWaveOutputs();
    dm.enableAllWaveInputs();
}

bool Finestra::keyPressed (const juce::KeyPress& k)
{
    auto comando = k.getModifiers().isCommandDown();
    auto c = k.getKeyCode();

    if (c == juce::KeyPress::spaceKey)                   contesto->esegui ("trasporto", { { "azione", "alterna" } });
    else if (c == juce::KeyPress::homeKey)               contesto->esegui ("trasporto", { { "azione", "inizio" } });
    else if (c == juce::KeyPress::upKey)                 contesto->esegui ("traccia_seleziona", { { "direzione", "su" } });
    else if (c == juce::KeyPress::downKey)               contesto->esegui ("traccia_seleziona", { { "direzione", "giu" } });
    else if (comando && k.getModifiers().isShiftDown() && (c == 'S' || c == 's')) salvaConNome();
    else if (comando && (c == 'S' || c == 's'))          contesto->esegui ("progetto_salva");
    else if (comando && k.getModifiers().isShiftDown() && (c == 'Z' || c == 'z')) contesto->esegui ("ripeti");
    else if (comando && (c == 'Z' || c == 'z'))          contesto->esegui ("annulla");
    else if (comando && (c == 'Y' || c == 'y'))          contesto->esegui ("ripeti");
    else if (c == juce::KeyPress::deleteKey || c == juce::KeyPress::backspaceKey)
    {
        auto a = vista->argomentiClipSelezionata();
        if (a.is_object())
            contesto->esegui ("clip_rimuovi", a);
    }
    else if (c == 'T' || c == 't')
    {
        auto a = vista->argomentiClipSelezionata();
        if (a.is_object())
            contesto->esegui ("clip_taglia", a);
    }
    else if (c == 'R' || c == 'r')    contesto->esegui ("traccia_arm", { { "traccia", "selezionata" }, { "armata", "alterna" } });
    else if (c == 'M' || c == 'm')    contesto->esegui ("mix_imposta", { { "traccia", "selezionata" }, { "muto", "alterna" } });
    else if (c == 'S' || c == 's')    contesto->esegui ("mix_imposta", { { "traccia", "selezionata" }, { "solo", "alterna" } });
    else if (c == 'L' || c == 'l')    contesto->esegui ("trasporto", { { "loop", "alterna" } });
    else                              return false;

    return true;
}

//==============================================================================
void Finestra::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);

    auto barra = getLocalBounds().withHeight (altezzaBarra).reduced (16, 0);

    g.setColour (colori::testo);
    g.setFont (juce::FontOptions (21.0f).withStyle ("Light"));
    g.drawText ("essenza", barra.withWidth (90).withTrimmedBottom (8), juce::Justification::centredLeft);
    g.setColour (colori::accento);
    g.fillRect (barra.getX(), barra.getY() + 40, 24, 2);

    g.setColour (colori::chiaro);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 22.0f, juce::Font::plain));
    g.drawText (posizione, xPosizione, 0, 140, altezzaBarra, juce::Justification::centredLeft);

    g.setColour (colori::linea);
    g.fillRect (0, altezzaBarra - 1, getWidth(), 1);

    auto stato = getLocalBounds().removeFromBottom (altezzaStato);
    g.fillRect (stato.withHeight (1));
    stato = stato.reduced (16, 0);

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (avviso.isNotEmpty() ? juce::Colour (0xffe0533a) : colori::secondario);
    g.drawText (avviso.isNotEmpty() ? avviso : statoSinistra, stato, juce::Justification::centredLeft, true);
    g.setColour (colori::secondario);
    g.drawText (statoDestra, stato, juce::Justification::centredRight, true);
    g.setColour (colori::testo);
    g.drawText (progetto, stato.withSizeKeepingCentre (320, stato.getHeight()), juce::Justification::centred, true);
}

void Finestra::resized()
{
    auto r = getLocalBounds();

    auto barra = r.removeFromTop (altezzaBarra).reduced (16, 10);
    barra.removeFromLeft (110);
    riavvolgi.setBounds (barra.removeFromLeft (38));
    barra.removeFromLeft (4);
    play.setBounds (barra.removeFromLeft (38));
    barra.removeFromLeft (4);
    stop.setBounds (barra.removeFromLeft (38));
    barra.removeFromLeft (4);
    registra.setBounds (barra.removeFromLeft (38));
    barra.removeFromLeft (4);
    loop.setBounds (barra.removeFromLeft (44));
    barra.removeFromLeft (4);
    base.setBounds (barra.removeFromLeft (44));
    barra.removeFromLeft (4);
    click.setBounds (barra.removeFromLeft (44));
    barra.removeFromLeft (4);
    preroll.setBounds (barra.removeFromLeft (38));
    barra.removeFromLeft (4);
    midiClock.setBounds (barra.removeFromLeft (44));

    xPosizione = barra.getX() + 8;
    barra.removeFromLeft (150);   // la posizione, disegnata in paint
    bpm.setBounds (barra.removeFromLeft (80));
    metro.setBounds (barra.removeFromLeft (44));

    audio.setBounds (barra.removeFromRight (64));
    barra.removeFromRight (4);
    salvaCome.setBounds (barra.removeFromRight (110));
    barra.removeFromRight (4);
    salva.setBounds (barra.removeFromRight (60));
    barra.removeFromRight (4);
    apri.setBounds (barra.removeFromRight (56));
    barra.removeFromRight (4);
    nuovo.setBounds (barra.removeFromRight (64));
    barra.removeFromRight (12);
    esporta.setBounds (barra.removeFromRight (64));
    barra.removeFromRight (4);
    importa.setBounds (barra.removeFromRight (64));
    barra.removeFromRight (4);
    aggiungi.setBounds (barra.removeFromRight (72));

    r.removeFromBottom (altezzaStato);
    schede.setBounds (r.removeFromBottom (juce::jmin (altezzaPannello, r.getHeight() / 2)));
    vista->setBounds (r);
}
