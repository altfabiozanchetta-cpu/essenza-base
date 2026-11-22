#pragma once

#include "../comandi/Registro.h"
#include "../Sessione.h"

// Il MIDI in ingresso e in uscita della DAW.
// - Tastiere: le loro note vanno alla traccia selezionata.
// - Mappe (mappe/*.json, una per dispositivo): ogni messaggio chiama un comando del registro.
// - Ritorno: lo stato del progetto torna ai LED delle superfici.
// Tutti i metodi pubblici vanno chiamati sul message thread.
class MappeMidi : private juce::Timer
{
public:
    MappeMidi (Registro&, Sessione&, juce::File cartella);
    ~MappeMidi() override;

    // Legge i file. Le mappe si controllano contro il registro: va chiamato dopo aver registrato tutti i comandi.
    void carica();

    json elenco() const;
    json dispositivi() const;
    json imposta (const json& mappa);

    void impara (const std::string& comando, const json& argomenti);
    void annullaImpara();

    bool eTastiera (const juce::String& dispositivo) const;
    bool eTastiera (te::InputDevice&) const;   // anche la tastiera a schermo

private:
    struct Mappa
    {
        juce::File file;
        json dati;
    };

    // Il motore consegna i messaggi sul thread MIDI: da lì si passa subito al message thread.
    struct Ascoltatore : te::InputDeviceInstance::Consumer
    {
        Ascoltatore (MappeMidi& m, juce::String d) : mappe (m), dispositivo (std::move (d)) {}
        void handleIncomingMidiMessage (const juce::MidiMessage&, te::MPESourceID) override;

        MappeMidi& mappe;
        const juce::String dispositivo;
    };

    struct Uscita
    {
        std::unique_ptr<juce::MidiOutput> porta;
        std::map<size_t, bool> acceso;
    };

    void timerCallback() override;

    void collegaIngressi();
    void creaTastieraSchermo();
    void aggiornaUscite();
    void riattivaIngressi();
    void aggiornaRitorno();
    void spegniTutto();

    // Il saluto all'avvio: un disegno sulla griglia per qualche secondo, poi i LED tornano allo stato.
    // true finché il saluto occupa i LED del dispositivo.
    bool salutoInCorso (const Mappa&, Uscita&, const json& stato);
    void mandaDisegno (const json& avvio, Uscita&, int colore);

    void ricevi (const juce::String& dispositivo, const juce::MidiMessage&);
    void applica (const Mappa&, const juce::MidiMessage&);
    void apprendi (const juce::String& dispositivo, const juce::MidiMessage&);

    const Mappa* mappaDi (const juce::String& dispositivo) const;
    void controlla (const json& mappa) const;
    void scrivi (const json& mappa);

    Registro& registro;
    Sessione& sessione;
    const juce::File cartella;

    std::vector<Mappa> mappe;
    juce::StringArray errori;

    std::map<juce::String, std::unique_ptr<Ascoltatore>> ascoltatori;
    std::map<juce::String, Uscita> uscite;
    std::map<juce::String, juce::uint32> fineSaluto;      // chi c'è è già stato salutato; 0 = saluto finito
    std::map<juce::String, juce::String> ultimiMessaggi;
    juce::StringArray porteIngresso;                       // le porte d'ingresso viste l'ultima volta da riattivaIngressi
    int conteggio = 0;

    std::optional<json> daImparare;
    json ultimoAppreso;
    std::string ultimoErrore;

    JUCE_DECLARE_WEAK_REFERENCEABLE (MappeMidi)
};
