#pragma once

#include "Parametri.h"
#include "../comune/Preset.h"
#include "../comune/Storia.h"

// Essenza Compressore: un rilevatore di picco unico per i due canali (l'immagine stereo non si sposta), curva con ginocchio
// morbido, attacco e rilascio sulla riduzione in dB, guadagno di compenso e mix per la compressione parallela.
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

    const juce::String getName() const override         { return "Essenza Compressore"; }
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
    essenza::Preset preset { parametri, "Essenza Compressore" };

    // Per l'interfaccia, il massimo dall'ultima lettura: picco che entra (lineare) e riduzione (dB).
    std::atomic<float> piccoIngresso { 0.0f }, riduzione { 0.0f };

private:
    float inviluppo = 0.0f;   // riduzione attuale in dB
    juce::SmoothedValue<float> compenso, mix;
    double fc = 48000.0;
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
