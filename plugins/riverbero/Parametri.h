#pragma once

#include "../comune/Essenza.h"

namespace riverbero
{
    using namespace essenza;

    namespace id
    {
        inline constexpr const char* dimensione  = "dimensione";
        inline constexpr const char* smorzamento = "smorzamento";
        inline constexpr const char* larghezza   = "larghezza";
        inline constexpr const char* preRitardo  = "preritardo";
        inline constexpr const char* tagliaBassi = "tagliabassi";
        inline constexpr const char* tagliaAlti  = "tagliaalti";
        inline constexpr const char* mix        = "mix";
    }

    constexpr float preRitardoMassimo = 0.2f;   // secondi

    // Il motore è il Freeverb di JUCE: retroazione dei filtri a pettine = 0,7 + 0,28 × dimensione.
    // La coda (fino a -60 dB) si stima dalla lunghezza media dei pettini, circa 31 ms.
    inline float coda (float dimensione, float smorzamento)
    {
        auto retroazione = juce::jmin (0.98f, 0.7f + 0.28f * dimensione);
        auto secondi = -3.0f * 0.031f / std::log10 (retroazione);
        return secondi * (1.0f - 0.13f * smorzamento);   // lo smorzamento accorcia soprattutto gli alti (tarato sulle misure)
    }

    // Un filtro del secondo ordine per colorare il riverbero (formule di R. Bristow-Johnson).
    struct Filtro
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};

        void imposta (bool passaAlto, double f, double fc)
        {
            f = juce::jlimit (10.0, fc * 0.45, f);
            auto w = juce::MathConstants<double>::twoPi * f / fc;
            auto cs = std::cos (w), alfa = std::sin (w) / (2.0 * 0.707);
            auto a0 = 1.0 + alfa;
            auto k = passaAlto ? (1.0 + cs) / 2.0 : (1.0 - cs) / 2.0;
            b0 = (float) (k / a0);
            b1 = (float) ((passaAlto ? -2.0 * k : 2.0 * k) / a0);
            b2 = b0;
            a1 = (float) (-2.0 * cs / a0);
            a2 = (float) ((1.0 - alfa) / a0);
        }

        void azzera()   { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }

        float processa (int c, float x)
        {
            auto y = b0 * x + z1[c];
            z1[c] = b1 * x - a1 * y + z2[c];
            z2[c] = b2 * x - a2 * y;
            return y;
        }
    };
}
