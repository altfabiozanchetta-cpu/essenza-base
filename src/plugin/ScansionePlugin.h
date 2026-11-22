#pragma once

#include <JuceHeader.h>

namespace te = tracktion;

// Cerca i VST3 su un thread in background. Ogni file viene aperto da un processo figlio (Essenza stessa):
// se un plugin va in crash o si blocca, cade il figlio e non la DAW. L'elenco trovato resta nelle impostazioni.
class ScansionePlugin : private juce::Thread,
                        private juce::Timer
{
public:
    explicit ScansionePlugin (te::Engine&);
    ~ScansionePlugin() override;

    struct Stato
    {
        bool inCorso = false;
        int fatti = 0, totale = 0;
        juce::String corrente;
        juce::StringArray falliti;
    };

    // Da chiamare sul message thread. 'daCapo' dimentica tutto e riprova anche i file falliti;
    // altrimenti si guardano solo i file nuovi o modificati. Se è già in corso non fa niente.
    void avvia (bool daCapo);

    Stato stato() const;

private:
    void run() override;
    void timerCallback() override;

    // Oltre questo tempo un plugin si considera bloccato (magari su una finestra di attivazione).
    static constexpr juce::uint32 limitePerFileMs = 120000;

    te::Engine& engine;

    juce::CriticalSection blocco;
    Stato attuale;

    std::atomic<juce::uint32> inizioFile { 0 };
    std::atomic<bool> fuoriTempo { false };
};
