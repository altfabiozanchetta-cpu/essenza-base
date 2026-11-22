#pragma once

#include "Voce.h"
#include <juce_dsp/juce_dsp.h>
#include "../comune/Preset.h"
#include "../comune/Storia.h"   // alza e leggi

// Essenza Synth: sottrattivo, otto voci. Due oscillatori con unisono, sub e rumore, un filtro a quattro forme con saturazione,
// due inviluppi, un LFO (anche a tempo), mono e legato con glide, chorus. La ruota aggiunge vibrato, il pedale tiene le note.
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

    const juce::String getName() const override         { return "Essenza Synth"; }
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

    float valore (const char* id) const                 { return parametri.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState parametri;
    essenza::Preset preset { parametri, "Essenza Synth" };

    // Per l'interfaccia: il picco in uscita dall'ultima lettura e quante voci suonano.
    std::atomic<float> piccoUscita { 0.0f };
    std::atomic<int> vociAttive { 0 };

    // Le ultime 1024 uscite (sinistro), per l'oscilloscopio: le scrive il thread audio, l'interfaccia le legge come vengono.
    static constexpr int lunghezzaTraccia = 1024;
    std::atomic<float> traccia[lunghezzaTraccia] {};
    std::atomic<int> testaTraccia { 0 };

private:
    void evento (const juce::MidiMessage&);
    void notaOn (int nota, float velocita);
    void notaOff (int nota);
    void suonaMono (int nota, float velocita, bool daCapo);
    void impostazioni (int campioni);

    synth::Voce vociSynth[synth::voci];
    synth::Impostazioni im;
    juce::Array<int> premute;          // le note tenute, in ordine (per mono e legato)
    bool pedale = false;
    float bend = 0.0f, ruota = 0.0f;   // bend da -1 a 1, ruota da 0 a 1
    float ultimaNota = 60.0f;
    uint32_t contatore = 0;
    int modoAttuale = 0;

    double faseLfo = 0.0;
    float casualeLfo = 0.0f, valoreLfo = 0.0f;
    juce::Random casuale;

    juce::AudioBuffer<float> miscela;   // sempre stereo; un'uscita mono riceve la media
    juce::dsp::Chorus<float> chorus;
    juce::SmoothedValue<float> guadagno;
    double fc = 48000.0;
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
