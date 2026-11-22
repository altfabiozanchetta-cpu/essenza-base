#pragma once

#include "Essenza.h"

namespace essenza
{
    // Il massimo dall'ultima lettura, senza blocchi: il thread audio alza, l'interfaccia legge e azzera.
    inline void alza (std::atomic<float>& a, float v)
    {
        auto attuale = a.load (std::memory_order_relaxed);
        while (v > attuale && ! a.compare_exchange_weak (attuale, v, std::memory_order_relaxed)) {}
    }

    inline float leggi (std::atomic<float>& a)   { return a.exchange (0.0f, std::memory_order_relaxed); }

    // Gli ultimi secondi che scorrono verso sinistra: il livello che entra in grigio dal basso,
    // la riduzione di guadagno in oro dall'alto. Per compressore e limiter.
    class Storia : public juce::Component
    {
    public:
        Storia (juce::Image gufo, float riduzioneMassimaDb);

        // Un passo, chiamato dal timer dell'interfaccia: livello in dBFS, riduzione in dB (positiva).
        void aggiungi (float livelloDb, float riduzioneDb);

        void paint (juce::Graphics&) override;

    private:
        static constexpr int passi = 150;   // 5 secondi a 30 Hz
        float livelli[passi], riduzioni[passi] {};
        int testa = 0;
        float scalaRiduzione;
        juce::Image gufo;
    };
}
