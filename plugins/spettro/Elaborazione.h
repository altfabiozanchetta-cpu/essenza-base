#pragma once

#include "Parametri.h"

// Essenza Spettro: analizzatore a 16 bande e due VU. L'audio passa intatto, si misura soltanto.
// Il thread audio scrive i livelli in atomici (il massimo dall'ultima lettura); l'interfaccia li legge e li azzera.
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

    const juce::String getName() const override         { return "Essenza Spettro"; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    double getTailLengthSeconds() const override        { return 0.0; }

    // I preset di fabbrica sono anche i "programmi" del plugin, così li vede qualsiasi host.
    int getNumPrograms() override;
    int getCurrentProgram() override                    { return programma; }
    void setCurrentProgram (int indice) override;
    const juce::String getProgramName (int indice) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Preset: di fabbrica (nel codice) e tuoi (file XML in Documenti\Essenza\Preset\Essenza Spettro).
    static juce::File cartellaPreset();
    static juce::StringArray presetFabbrica();
    juce::StringArray presetUtente() const;
    void applicaFabbrica (int indice);
    bool caricaUtente (const juce::String& nome);
    bool salvaUtente (const juce::String& nome);
    bool eliminaUtente (const juce::String& nome);
    juce::String nomePreset() const;

    float valore (const char* id) const                 { return parametri.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState parametri;

    // Letture per l'interfaccia: livello efficace lineare, il più alto dall'ultima lettura.
    std::atomic<float> bande[2][spettro::numeroBande] {};
    std::atomic<float> efficace[2] {};
    std::atomic<float> piccoCampione[2] {};

    static float leggi (std::atomic<float>& a)          { return a.exchange (0.0f, std::memory_order_relaxed); }

private:
    struct Biquad
    {
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        void passaBanda (double f, double fc, double q);
        void azzera()                     { z1 = z2 = 0.0f; }

        float processa (float x)
        {
            auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void impostaNome (const juce::String& nome);
    void impostaParametro (const char* id, float valoreReale);

    Biquad filtri[2][spettro::numeroBande][2];   // due passa-banda in cascata per banda: fianchi a 12 dB/ottava
    float inviluppo[2][spettro::numeroBande] {};
    float coeffBanda[spettro::numeroBande] {};
    float inviluppoVu[2] {};
    float coeffVu = 0.0f;
    int programma = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Elaborazione)
};
