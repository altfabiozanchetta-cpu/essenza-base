#pragma once

#include "../comune/Preset.h"
#include "../comune/Storia.h"

namespace limiter::id
{
    inline constexpr const char* ingresso = "ingresso";
    inline constexpr const char* tetto    = "tetto";
    inline constexpr const char* rilascio = "rilascio";
}

// Essenza Limiter: nessun campione supera il tetto. L'audio arriva con 1,5 ms di ritardo, così il guadagno comincia a scendere
// prima del picco: per ogni campione il guadagno richiesto, il minimo sulla finestra, il rilascio, poi una media sulla stessa
// finestra che rende la discesa morbida senza mai superare quanto richiesto. Il ritardo è dichiarato all'host.
class Elaborazione : public juce::AudioProcessor
{
public:
    Elaborazione();

    void prepareToPlay (double frequenza, int blocco) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                     { return true; }

    const juce::String getName() const override         { return "Essenza Limiter"; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override                    { return programma; }
    void setCurrentProgram (int indice) override;
    const juce::String getProgramName (int indice) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray presetFabbrica();
    void applicaFabbrica (int indice);

    float valore (const char* id) const                 { return parametri.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState parametri;
    essenza::Preset preset { parametri, "Essenza Limiter" };

    // Per l'interfaccia, il massimo dall'ultima lettura (lineari, la riduzione in dB).
    std::atomic<float> piccoIngresso { 0.0f }, piccoUscita { 0.0f }, riduzione { 0.0f };

    static constexpr double anticipo = 0.0015;   // secondi

private:
    int finestra = 1;                       // campioni di anticipo + 1
    std::vector<float> richieste, rilasciati, ritardoL, ritardoR;
    int posizione = 0, posizioneRitardo = 0;
    double somma = 0.0;
    float ultimo = 1.0f;
    juce::SmoothedValue<float> spinta;
    double fc = 48000.0;
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
