#include "Preset.h"

namespace essenza
{
    namespace
    {
        constexpr int primoUtente = 101;   // gli id del menu: 1.. di fabbrica, 101.. tuoi
        constexpr int idEsporta = 9001, idImporta = 9002;
        constexpr int passiAlSecondo = 10;
    }

    Preset::Preset (juce::AudioProcessorValueTreeState& p, juce::String nomePlugin) : parametri (p), plugin (std::move (nomePlugin)) {}

    juce::File Preset::cartella() const
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Essenza").getChildFile ("Preset").getChildFile (plugin);
    }

    juce::StringArray Preset::utente() const
    {
        juce::StringArray nomi;
        for (auto& f : cartella().findChildFiles (juce::File::findFiles, false, "*.xml"))
            nomi.add (f.getFileNameWithoutExtension());
        nomi.sortNatural();
        return nomi;
    }

    void Preset::imposta (const juce::String& id, float valoreReale)
    {
        if (auto* p = parametri.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (valoreReale));
    }

    juce::String Preset::nome() const                    { return parametri.state.getProperty ("preset").toString(); }
    void Preset::impostaNome (const juce::String& nome)  { parametri.state.setProperty ("preset", nome, nullptr); }

    bool Preset::carica (const juce::String& nome)
    {
        auto xml = juce::XmlDocument::parse (cartella().getChildFile (nome + ".xml"));
        if (xml == nullptr)
            return false;

        // Parametro per parametro e avvisando l'host, che così sa del cambio.
        auto stato = juce::ValueTree::fromXml (*xml);
        for (auto figlio : stato)
            if (figlio.hasProperty ("id") && figlio.hasProperty ("value"))
                imposta (figlio["id"].toString(), (float) figlio["value"]);

        impostaNome (nome);
        return true;
    }

    bool Preset::salva (const juce::String& nome)
    {
        auto pulito = juce::File::createLegalFileName (nome.trim());
        if (pulito.isEmpty() || ! cartella().createDirectory())
            return false;

        impostaNome (pulito);
        auto xml = parametri.copyState().createXml();
        return xml != nullptr && xml->writeTo (cartella().getChildFile (pulito + ".xml"));
    }

    bool Preset::elimina (const juce::String& nome)
    {
        return cartella().getChildFile (nome + ".xml").deleteFile();
    }

    bool Preset::esporta (const juce::File& file) const
    {
        auto xml = parametri.copyState().createXml();
        return xml != nullptr && xml->writeTo (file);
    }

    juce::String Preset::importa (const juce::File& file)
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr || ! xml->hasTagName (parametri.state.getType().toString()))
            return {};

        // Il nome dal file, senza il «<plugin> - » che Esporta mette davanti.
        auto nome = file.getFileNameWithoutExtension();
        if (nome.startsWith (plugin + " - "))
            nome = nome.substring (plugin.length() + 3);
        nome = juce::File::createLegalFileName (nome.trim());
        if (nome.isEmpty())
            nome = "Importato";

        if (! cartella().createDirectory())
            return {};

        auto destinazione = cartella().getChildFile (nome + ".xml");
        for (int n = 2; destinazione.existsAsFile() && destinazione != file && ! destinazione.hasIdenticalContentTo (file); ++n)
            destinazione = cartella().getChildFile (nome + " (" + juce::String (n) + ").xml");

        nome = destinazione.getFileNameWithoutExtension();
        if (! destinazione.existsAsFile())
        {
            xml->setAttribute ("preset", nome);
            if (! xml->writeTo (destinazione))
                return {};
        }

        return carica (nome) ? nome : juce::String();
    }

    //==============================================================================
    BarraPreset::BarraPreset (Preset& p, juce::StringArray f, std::function<void (int)> applica)
        : preset (p), fabbrica (std::move (f)), applicaFabbrica (std::move (applica))
    {
        addAndMakeVisible (menu);
        menu.setTextWhenNothingSelected ("Preset");
        menu.onChange = [this] { scelto(); };

        addChildComponent (nomeNuovo);
        nomeNuovo.setFont (juce::FontOptions (13.0f));
        nomeNuovo.setTextToShowWhenEmpty ("Nome del preset, Invio per salvare", colori::secondario);
        nomeNuovo.onReturnKey = [this] { chiudiSalvataggio (true); };
        nomeNuovo.onEscapeKey = [this] { chiudiSalvataggio (false); };
        nomeNuovo.onFocusLost = [this] { chiudiSalvataggio (false); };

        addAndMakeVisible (salva);
        addAndMakeVisible (elimina);
        salva.onClick = [this] { apriSalvataggio(); };
        elimina.onClick = [this] { eliminaScelto(); };

        riempi();
        startTimerHz (passiAlSecondo);
    }

    void BarraPreset::resized()
    {
        auto r = getLocalBounds();
        elimina.setBounds (r.removeFromRight (70));
        r.removeFromRight (6);
        salva.setBounds (r.removeFromRight (60));
        r.removeFromRight (6);
        menu.setBounds (r);
        nomeNuovo.setBounds (r);
    }

    void BarraPreset::timerCallback()
    {
        // L'host può aver caricato uno stato o un programma.
        if (preset.nome() != mostrato && ! nomeNuovo.isVisible())
            riempi();

        if (confermaElimina > 0 && --confermaElimina == 0)
            elimina.setButtonText ("Elimina");
    }

    void BarraPreset::riempi()
    {
        mostrato = preset.nome();
        menu.clear (juce::dontSendNotification);

        menu.addSectionHeading ("Di fabbrica");
        for (int i = 0; i < fabbrica.size(); ++i)
            menu.addItem (fabbrica[i], 1 + i);

        auto tuoi = preset.utente();
        if (! tuoi.isEmpty())
        {
            menu.addSeparator();
            menu.addSectionHeading ("Tuoi");
            for (int i = 0; i < tuoi.size(); ++i)
                menu.addItem (tuoi[i], primoUtente + i);
        }

        menu.addSeparator();
        menu.addItem ("Esporta su file...", idEsporta);
        menu.addItem ("Importa da file...", idImporta);

        // Prima i tuoi: un preset salvato con il nome di uno di fabbrica è il tuo.
        auto id = 0;
        if (auto i = tuoi.indexOf (mostrato); i >= 0)          id = primoUtente + i;
        else if (auto f = fabbrica.indexOf (mostrato); f >= 0) id = 1 + f;

        if (id > 0) menu.setSelectedId (id, juce::dontSendNotification);
        else        menu.setText (mostrato, juce::dontSendNotification);

        elimina.setEnabled (id >= primoUtente);
    }

    void BarraPreset::scelto()
    {
        auto id = menu.getSelectedId();
        if (id <= 0)
            return;

        // Le due voci di scambio non sono preset: il menu torna a mostrare quello in uso.
        if (id == idEsporta || id == idImporta)
        {
            riempi();
            if (id == idEsporta) esportaSuFile();
            else                 importaDaFile();
            return;
        }

        if (id < primoUtente)
            applicaFabbrica (id - 1);
        else
            preset.carica (menu.getText());

        riempi();
    }

    void BarraPreset::apriSalvataggio()
    {
        nomeNuovo.setText (mostrato, false);
        menu.setVisible (false);
        nomeNuovo.setVisible (true);
        nomeNuovo.grabKeyboardFocus();
        nomeNuovo.selectAll();
    }

    void BarraPreset::chiudiSalvataggio (bool conferma)
    {
        if (! nomeNuovo.isVisible())
            return;

        nomeNuovo.setVisible (false);   // prima di salvare: onFocusLost non deve ripassare di qui
        menu.setVisible (true);

        if (conferma)
            preset.salva (nomeNuovo.getText());

        riempi();
    }

    void BarraPreset::eliminaScelto()
    {
        if (menu.getSelectedId() < primoUtente)
            return;

        // Il primo clic chiede conferma, il secondo (entro tre secondi) elimina.
        if (confermaElimina <= 0)
        {
            confermaElimina = 3 * passiAlSecondo;
            elimina.setButtonText ("Conferma");
            return;
        }

        confermaElimina = 0;
        elimina.setButtonText ("Elimina");
        preset.elimina (menu.getText());
        riempi();
    }

    void BarraPreset::esportaSuFile()
    {
        // Sul Desktop, con il nome del plugin davanti: chi lo riceve capisce dove va.
        auto nome = mostrato.isEmpty() ? juce::String ("Preset") : mostrato;
        auto iniziale = juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                            .getChildFile (juce::File::createLegalFileName (preset.nomePlugin() + " - " + nome) + ".xml");

        scelta = std::make_unique<juce::FileChooser> ("Esporta il preset", iniziale, "*.xml");
        juce::Component::SafePointer<BarraPreset> io (this);
        scelta->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                 | juce::FileBrowserComponent::warnAboutOverwriting,
                             [io] (const juce::FileChooser& fc)
                             {
                                 auto file = fc.getResult();
                                 if (io == nullptr || file == juce::File())
                                     return;
                                 file = file.withFileExtension ("xml");
                                 if (! io->preset.esporta (file))
                                     io->avvisa ("Non sono riuscito a scrivere " + file.getFullPathName());
                             });
    }

    void BarraPreset::importaDaFile()
    {
        scelta = std::make_unique<juce::FileChooser> ("Importa un preset",
                                                      juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.xml");
        juce::Component::SafePointer<BarraPreset> io (this);
        scelta->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [io] (const juce::FileChooser& fc)
                             {
                                 auto file = fc.getResult();
                                 if (io == nullptr || file == juce::File())
                                     return;
                                 if (io->preset.importa (file).isEmpty())
                                     io->avvisa ("Il file "_u + file.getFileName() + " non è un preset di "_u + io->preset.nomePlugin() + ".");
                                 io->riempi();
                             });
    }

    void BarraPreset::avvisa (const juce::String& messaggio)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (preset.nomePlugin())
                                          .withMessage (messaggio)
                                          .withButton ("OK")
                                          .withAssociatedComponent (this),
                                      nullptr);
    }
}
