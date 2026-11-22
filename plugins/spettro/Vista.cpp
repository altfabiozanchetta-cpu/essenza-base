#include "Vista.h"

using namespace spettro;

namespace
{
    constexpr int larghezzaFinestra = 900, altezzaFinestra = 540;
    constexpr int primoUtente = 101;   // gli id del menu dei preset: 1.. di fabbrica, 101.. tuoi
}

Vista::Vista (Elaborazione& e) : AudioProcessorEditor (e), elab (e), spettro (e)
{
    setLookAndFeel (&stile);

    addAndMakeVisible (spettro);
    addAndMakeVisible (vuSinistro);
    addAndMakeVisible (vuDestro);

    manopola (sensibilita, id::sensibilita, aSensibilita);
    manopola (decadimento, id::decadimento, aDecadimento);
    manopola (riferimento, id::riferimento, aRiferimento);
    sensibilita.setDoubleClickReturnValue (true, 0.0);
    decadimento.setDoubleClickReturnValue (true, 24.0);
    riferimento.setDoubleClickReturnValue (true, -18.0);

    menu (modo, sceltaModo(), id::modo, aModo);
    menu (canali, sceltaCanali(), id::canali, aCanali);
    menu (colori, sceltaColori(), id::colori, aColori);
    menu (dinamica, sceltaDinamica(), id::dinamica, aDinamica);
    menu (picco, sceltaPicco(), id::picco, aPicco);

    addAndMakeVisible (gufo);
    aGufo = std::make_unique<Attacco::ButtonAttachment> (elab.parametri, id::gufo, gufo);

    addAndMakeVisible (preset);
    preset.setTextWhenNothingSelected ("Preset");
    preset.onChange = [this] { sceltoPreset(); };

    addChildComponent (nomeNuovo);
    nomeNuovo.setFont (juce::FontOptions (13.0f));
    nomeNuovo.setTextToShowWhenEmpty ("Nome del preset, Invio per salvare", colori::secondario);
    nomeNuovo.onReturnKey = [this] { chiudiSalvataggio (true); };
    nomeNuovo.onEscapeKey = [this] { chiudiSalvataggio (false); };
    nomeNuovo.onFocusLost = [this] { chiudiSalvataggio (false); };

    addAndMakeVisible (salva);
    addAndMakeVisible (elimina);
    salva.onClick = [this] { apriSalvataggio(); };
    elimina.onClick = [this] { eliminaPreset(); };

    riempiPreset();

    setSize (larghezzaFinestra, altezzaFinestra);
    ultimo = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (50);
}

Vista::~Vista()
{
    setLookAndFeel (nullptr);
}

void Vista::manopola (juce::Slider& s, const char* id, std::unique_ptr<Attacco::SliderAttachment>& attacco)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 90, 16);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
    attacco = std::make_unique<Attacco::SliderAttachment> (elab.parametri, id, s);
}

void Vista::menu (juce::ComboBox& c, const juce::StringArray& scelte, const char* id, std::unique_ptr<Attacco::ComboBoxAttachment>& attacco)
{
    c.addItemList (scelte, 1);
    addAndMakeVisible (c);
    attacco = std::make_unique<Attacco::ComboBoxAttachment> (elab.parametri, id, c);
}

//==============================================================================
void Vista::timerCallback()
{
    auto adesso = juce::Time::getMillisecondCounterHiRes();
    auto secondi = (float) juce::jlimit (0.0, 0.1, (adesso - ultimo) * 0.001);
    ultimo = adesso;

    spettro.aggiorna (secondi);

    auto rif = elab.valore (id::riferimento);
    vuSinistro.aggiorna (Elaborazione::leggi (elab.efficace[0]), Elaborazione::leggi (elab.piccoCampione[0]), rif, secondi);
    vuDestro.aggiorna   (Elaborazione::leggi (elab.efficace[1]), Elaborazione::leggi (elab.piccoCampione[1]), rif, secondi);

    // L'host può aver caricato uno stato o un programma.
    if (elab.nomePreset() != presetMostrato && ! nomeNuovo.isVisible())
        riempiPreset();

    if (confermaElimina > 0.0f)
    {
        confermaElimina -= secondi;
        if (confermaElimina <= 0.0f)
            elimina.setButtonText ("Elimina");
    }
}

//==============================================================================
void Vista::riempiPreset()
{
    presetMostrato = elab.nomePreset();
    preset.clear (juce::dontSendNotification);

    auto fabbrica = Elaborazione::presetFabbrica();
    preset.addSectionHeading ("Di fabbrica");
    for (int i = 0; i < fabbrica.size(); ++i)
        preset.addItem (fabbrica[i], 1 + i);

    auto tuoi = elab.presetUtente();
    if (! tuoi.isEmpty())
    {
        preset.addSeparator();
        preset.addSectionHeading ("Tuoi");
        for (int i = 0; i < tuoi.size(); ++i)
            preset.addItem (tuoi[i], primoUtente + i);
    }

    // Prima i tuoi: un preset salvato con il nome di uno di fabbrica è il tuo.
    auto id = 0;
    if (auto i = tuoi.indexOf (presetMostrato); i >= 0)          id = primoUtente + i;
    else if (auto f = fabbrica.indexOf (presetMostrato); f >= 0) id = 1 + f;

    if (id > 0) preset.setSelectedId (id, juce::dontSendNotification);
    else        preset.setText (presetMostrato, juce::dontSendNotification);

    elimina.setEnabled (id >= primoUtente);
}

void Vista::sceltoPreset()
{
    auto id = preset.getSelectedId();
    if (id <= 0)
        return;

    if (id < primoUtente)
        elab.applicaFabbrica (id - 1);
    else
        elab.caricaUtente (preset.getText());

    riempiPreset();
}

void Vista::apriSalvataggio()
{
    nomeNuovo.setBounds (preset.getBounds());
    nomeNuovo.setText (presetMostrato, false);
    preset.setVisible (false);
    nomeNuovo.setVisible (true);
    nomeNuovo.grabKeyboardFocus();
    nomeNuovo.selectAll();
}

void Vista::chiudiSalvataggio (bool conferma)
{
    if (! nomeNuovo.isVisible())
        return;

    nomeNuovo.setVisible (false);   // prima di salvare: onFocusLost non deve ripassare di qui
    preset.setVisible (true);

    if (conferma)
        elab.salvaUtente (nomeNuovo.getText());

    riempiPreset();
}

void Vista::eliminaPreset()
{
    if (preset.getSelectedId() < primoUtente)
        return;

    // Il primo clic chiede conferma, il secondo (entro tre secondi) elimina.
    if (confermaElimina <= 0.0f)
    {
        confermaElimina = 3.0f;
        elimina.setButtonText ("Conferma");
        return;
    }

    confermaElimina = 0.0f;
    elimina.setButtonText ("Elimina");
    elab.eliminaUtente (preset.getText());
    riempiPreset();
}

//==============================================================================
void Vista::paint (juce::Graphics& g)
{
    g.fillAll (colori::fondo);

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("ESSENZA", 16, 8, 120, 12, juce::Justification::centredLeft);
    g.setColour (colori::chiaro);
    g.setFont (juce::FontOptions (21.0f).withStyle ("Light"));
    g.drawText ("Spettro", 16, 18, 200, 24, juce::Justification::centredLeft);

    g.setColour (colori::secondario);
    g.setFont (juce::FontOptions (11.0f));
    for (auto& [area, testo] : etichette)
        g.drawText (testo, area, juce::Justification::centred);
}

void Vista::resized()
{
    etichette.clear();
    auto r = getLocalBounds().reduced (14, 0);

    // In alto: preset.
    auto testa = r.removeFromTop (50).withTrimmedTop (12).withTrimmedBottom (10);
    elimina.setBounds (testa.removeFromRight (74));
    testa.removeFromRight (6);
    salva.setBounds (testa.removeFromRight (64));
    testa.removeFromRight (6);
    preset.setBounds (testa.removeFromRight (240));
    nomeNuovo.setBounds (preset.getBounds());

    r.removeFromBottom (14);
    auto basso = r.removeFromBottom (172);
    r.removeFromBottom (12);
    spettro.setBounds (r);

    vuSinistro.setBounds (basso.removeFromLeft (250));
    basso.removeFromLeft (10);
    vuDestro.setBounds (basso.removeFromLeft (250));
    basso.removeFromLeft (14);

    // Tre manopole in fila, sotto i menu in due righe da tre.
    auto manopole = basso.removeFromTop (88);
    auto larghezzaManopola = manopole.getWidth() / 3;
    std::pair<juce::Slider*, const char*> elencoManopole[] = { { &sensibilita, "Sensibilità" }, { &decadimento, "Decadimento" },
                                                               { &riferimento, "0 VU" } };
    for (auto& [s, nome] : elencoManopole)
    {
        auto cella = manopole.removeFromLeft (larghezzaManopola);
        etichette.add ({ cella.removeFromTop (13), juce::String::fromUTF8 (nome) });
        s->setBounds (cella);
    }

    basso.removeFromTop (6);
    auto larghezzaMenu = (basso.getWidth() - 12) / 3;
    std::pair<juce::Component*, const char*> elencoMenu[] = { { &modo, "Modo" }, { &colori, "Colori" }, { &canali, "Canali" },
                                                              { &dinamica, "Dinamica" }, { &picco, "Tenuta picco" }, { &gufo, "" } };
    for (int riga = 0; riga < 2; ++riga)
    {
        auto fila = basso.removeFromTop (38);
        for (int colonna = 0; colonna < 3; ++colonna)
        {
            auto& [componente, nome] = elencoMenu[riga * 3 + colonna];
            auto cella = fila.removeFromLeft (larghezzaMenu);
            fila.removeFromLeft (6);
            etichette.add ({ cella.removeFromTop (14), nome });
            componente->setBounds (cella.withHeight (22));
        }
    }
}
