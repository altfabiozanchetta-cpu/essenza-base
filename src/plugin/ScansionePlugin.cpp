#include "ScansionePlugin.h"

ScansionePlugin::ScansionePlugin (te::Engine& e) : juce::Thread ("Scansione plugin"), engine (e)
{
    attuale.falliti = engine.getPluginManager().knownPluginList.getBlacklistedFiles();
}

ScansionePlugin::~ScansionePlugin()
{
    stopTimer();
    signalThreadShouldExit();
    engine.getPluginManager().abortCurrentPluginScan();
    stopThread (10000);
}

ScansionePlugin::Stato ScansionePlugin::stato() const
{
    const juce::ScopedLock sl (blocco);
    return attuale;
}

void ScansionePlugin::avvia (bool daCapo)
{
    if (isThreadRunning())
        return;

    auto& elenco = engine.getPluginManager().knownPluginList;

    if (daCapo)
    {
        elenco.clear();
        elenco.clearBlacklistedFiles();
    }

    {
        const juce::ScopedLock sl (blocco);
        attuale = {};
        attuale.inCorso = true;
        attuale.falliti = elenco.getBlacklistedFiles();
    }

    fuoriTempo = false;
    inizioFile = juce::Time::getMillisecondCounter();
    startThread();
    startTimer (1000);
}

void ScansionePlugin::run()
{
    auto& manager = engine.getPluginManager();
    auto& elenco = manager.knownPluginList;

    for (auto* formato : manager.pluginFormatManager.getFormats())
    {
        if (formato->getName() != "VST3")
            continue;

        // Oltre alle cartelle di sistema, Documenti\Essenza\VST3: lì finiscono i nostri plugin, senza diritti di amministratore.
        auto percorsi = formato->getDefaultLocationsToSearch();
        percorsi.add (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Essenza").getChildFile ("VST3"));
        auto file = formato->searchPathsForPlugins (percorsi, true, false);

        {
            const juce::ScopedLock sl (blocco);
            attuale.totale = file.size();
        }

        for (auto& f : file)
        {
            if (threadShouldExit())
                break;

            {
                const juce::ScopedLock sl (blocco);
                attuale.corrente = f;
            }

            auto eraEscluso = elenco.getBlacklistedFiles().contains (f);
            inizioFile = juce::Time::getMillisecondCounter();

            juce::OwnedArray<juce::PluginDescription> trovati;
            elenco.scanAndAddFile (f, true, trovati, *formato);

            // Interrotta dalla chiusura di Essenza: il plugin non ha nessuna colpa.
            if (threadShouldExit())
            {
                if (! eraEscluso)
                    elenco.removeFromBlacklist (f);
                break;
            }

            // Il figlio bloccato si elimina qui: il prossimo file ne avvia uno nuovo.
            if (fuoriTempo.exchange (false))
                elenco.scanFinished();

            const juce::ScopedLock sl (blocco);
            ++attuale.fatti;

            if (elenco.getBlacklistedFiles().contains (f))
                attuale.falliti.addIfNotAlreadyThere (f);
        }
    }

    elenco.scanFinished();

    const juce::ScopedLock sl (blocco);
    attuale.inCorso = false;
    attuale.corrente = {};
}

void ScansionePlugin::timerCallback()
{
    if (! isThreadRunning())
    {
        stopTimer();
        return;
    }

    if (juce::Time::getMillisecondCounter() - inizioFile.load() > limitePerFileMs && ! fuoriTempo.exchange (true))
        engine.getPluginManager().abortCurrentPluginScan();
}
