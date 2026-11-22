#pragma once

#include <JuceHeader.h>

namespace te = tracktion;

// Il progetto aperto: un solo Edit alla volta. Tutti i metodi vanno chiamati sul message thread.
class Sessione : public juce::ChangeBroadcaster,
                 private te::TransportControl::Listener
{
public:
    explicit Sessione (te::Engine&);
    ~Sessione() override;

    te::Engine& engine;

    te::Edit& edit() const          { return *editCorrente; }
    juce::File file() const;

    void nuovo (const juce::File&);
    void apri (const juce::File&);
    void salva (const juce::File& comeNuovo = {});

    // La traccia selezionata riceve le note delle tastiere. Non si salva nel progetto: si riparte dalla prima.
    te::AudioTrack* selezionata() const;
    void seleziona (te::AudioTrack&);

    // Cartella predefinita dei progetti: Documenti\Essenza\Progetti
    static juce::File cartellaProgetti();

    // Documenti\Essenza\Impostazioni: fuori da AppData, che Windows reindirizza per i programmi avviati da un'app in pacchetto
    // come Claude. Così le impostazioni sono le stesse chiunque avvii Essenza.
    static juce::File cartellaImpostazioni();

    // Documenti\Essenza\<nome> (Mappe, Modelli): si scrivono, quindi non possono stare accanto all'exe in Programmi.
    // Al primo avvio ci si copiano gli esempi dell'installazione (cartella <nome in minuscolo> accanto all'exe)
    // o, in una build di sviluppo, quelli del sorgente.
    static juce::File cartellaDati (const juce::String& nome, const juce::File& delSorgente);
    juce::File prossimoNomeLibero() const;

    static constexpr const char* estensione = ".essenza";

    // La finestra Tracce la apre l'interfaccia; il comando tracce_finestra passa da qui. Vuota senza interfaccia.
    std::function<void (bool apri)> finestraTracce;

private:
    void imposta (std::unique_ptr<te::Edit>);

    // Registrando in loop il motore fa una clip audio con una presa per giro e suona la prima: si tiene l'ultimo giro completo.
    void recordingFinished (te::InputDeviceInstance&, te::EditItemID, const juce::ReferenceCountedArray<te::Clip>&) override;

    std::unique_ptr<te::Edit> editCorrente;
    te::EditItemID idSelezionata;
};
