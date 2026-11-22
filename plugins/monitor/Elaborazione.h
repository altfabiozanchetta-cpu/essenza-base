#pragma once

#include "Messaggio.h"
#include <deque>

namespace monitor::id
{
    // Filtri di cattura: ciò che non passa non si vede, non si conta e non va nel log.
    inline constexpr const char* note       = "note";
    inline constexpr const char* cc         = "cc";
    inline constexpr const char* pitchBend  = "pitch_bend";
    inline constexpr const char* aftertouch = "aftertouch";
    inline constexpr const char* programma  = "programma";
    inline constexpr const char* sysex      = "sysex";
    inline constexpr const char* sistema    = "sistema";     // start, stop, continue, posizione...
    inline constexpr const char* clock      = "clock";       // spento di norma
    inline constexpr const char* sensing    = "sensing";     // spento di norma
    inline constexpr const char* canale     = "canale";      // 0 = tutti
    inline constexpr const char* notaMin    = "nota_min";
    inline constexpr const char* notaMax    = "nota_max";
    inline constexpr const char* numeroCc   = "numero_cc";   // -1 = tutti
    inline constexpr const char* pausa      = "pausa";
    inline constexpr const char* log        = "log";         // il numero del file corrente-<n>.jsonl
}

// Essenza Monitor MIDI: il MIDI e l'audio passano intatti. Il thread audio copia ogni messaggio in una coda a capacità fissa
// (niente allocazioni); sul message thread un timer la svuota 30 volte al secondo, applica i filtri, tiene gli ultimi messaggi
// per lo schermo e li scrive in Documenti\Essenza\Log MIDI\corrente-<n>.jsonl, dove li legge il comando midi_log di Essenza.
class Elaborazione : public juce::AudioProcessor,
                     private juce::Timer
{
public:
    Elaborazione();
    ~Elaborazione() override;

    void prepareToPlay (double frequenza, int) override  { fc = frequenza; }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return "Essenza Monitor MIDI"; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return true; }
    double getTailLengthSeconds() const override        { return 0.0; }

    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override    { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Per l'interfaccia (message thread).
    static juce::File cartella();
    juce::File fileCorrente() const;
    const std::deque<monitor::Evento>& storia() const   { return eventi; }
    juce::int64 totale() const                          { return numerati; }   // cresce a ogni messaggio catturato
    int conteggio (monitor::Tipo t) const               { return contatori[(size_t) t]; }
    int persi() const                                   { return (int) traboccati.load(); }
    bool inPausa() const                                { return valore (monitor::id::pausa) > 0.5f; }
    void cancella();
    juce::File salva (const juce::String& formato);      // "txt", "csv" o "json": il file scritto

    float valore (const char* id) const                 { return parametri.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState parametri;

    static constexpr int capacitaStoria = 20000;
    static constexpr juce::int64 dimensioneMassima = 4 * 1024 * 1024;   // poi corrente-<n>.jsonl diventa corrente-<n>.1.jsonl

private:
    void timerCallback() override;
    bool passa (const monitor::Evento&) const;
    void scrivi (const juce::String& righe);
    void numeroLibero();

    // La coda tra il thread audio e il message thread.
    static constexpr int capacitaCoda = 8192;
    juce::AbstractFifo coda { capacitaCoda };
    std::vector<monitor::Evento> posti = std::vector<monitor::Evento> (capacitaCoda);
    std::atomic<juce::uint32> traboccati { 0 };

    std::deque<monitor::Evento> eventi;
    std::array<int, monitor::numeroTipi> contatori {};
    juce::int64 numerati = 0;

    std::unique_ptr<juce::FileOutputStream> uscita;
    int numeroAperto = 0;
    double fc = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
