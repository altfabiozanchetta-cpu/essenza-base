#pragma once

#include "Tamburi.h"
#include "../comune/Preset.h"
#include "../comune/Storia.h"   // alza e leggi

// Essenza Batteria: otto pezzi sintetizzati sulle note General MIDI (cassa 36, rullante 38, battimani 39, charleston chiuso 42
// e aperto 46, tom 45 e 50, piatto 49). Per ogni pezzo livello, accordatura e lunghezza; in uscita grinta e volume.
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

    const juce::String getName() const override         { return "Essenza Batteria"; }
    bool acceptsMidi() const override                   { return true; }
    bool producesMidi() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override                    { return programma; }
    void setCurrentProgram (int indice) override;
    const juce::String getProgramName (int indice) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray presetFabbrica();
    void applicaFabbrica (int indice);

    float valore (const juce::String& id) const         { return parametri.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState parametri;
    essenza::Preset preset { parametri, "Essenza Batteria" };

    // Dall'interfaccia: un clic su un pad chiede un colpo (la velocità), il thread audio lo prende al blocco dopo.
    std::atomic<float> richieste[batteria::pezzi] {};
    // Per l'interfaccia: la velocità più forte arrivata a ogni pezzo dall'ultima lettura, e il picco in uscita.
    std::atomic<float> colpi[batteria::pezzi] {};
    std::atomic<float> piccoUscita { 0.0f };

private:
    void colpisci (int pezzo, float velocita);

    batteria::Tamburo tamburi[batteria::pezzi];
    juce::AudioBuffer<float> miscela;
    juce::SmoothedValue<float> guadagno;
    double fc = 48000.0;
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
