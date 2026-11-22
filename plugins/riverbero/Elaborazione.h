#pragma once

#include "Parametri.h"
#include "../comune/Preset.h"

// Essenza Riverbero: il minimo per dare spazio e apertura a voci e pianoforte. Pre-ritardo, poi il Freeverb di JUCE,
// poi un passa-alto e un passa-basso che colorano solo il riverbero; il mix sta in fondo.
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

    const juce::String getName() const override         { return "Essenza Riverbero"; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    double getTailLengthSeconds() const override;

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
    essenza::Preset preset { parametri, "Essenza Riverbero" };

private:
    juce::Reverb motore;
    riverbero::Filtro tagliaBassi, tagliaAlti;
    float ultimiTagli[2] {};

    juce::AudioBuffer<float> ritardo, umido;
    int scrittura = 0;
    juce::SmoothedValue<float> mix, campioniRitardo;
    double fc = 48000.0;
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
