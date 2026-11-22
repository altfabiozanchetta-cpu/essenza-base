#pragma once

#include "../comune/Essenza.h"
#include <complex>

namespace eq
{
    using namespace essenza;

    constexpr int numeroBande = 6;

    // La prima e l'ultima banda scelgono la forma; quelle in mezzo sono campane.
    enum class Forma { campana, scaffaleBasso, scaffaleAlto, passaAlto, passaBasso };

    inline juce::StringArray sceltaForma()      { return { "Taglio", "Scaffale", "Campana" }; }

    inline Forma forma (int banda, int scelta)
    {
        if (banda == 0)               return scelta == 0 ? Forma::passaAlto  : scelta == 1 ? Forma::scaffaleBasso : Forma::campana;
        if (banda == numeroBande - 1) return scelta == 0 ? Forma::passaBasso : scelta == 1 ? Forma::scaffaleAlto  : Forma::campana;
        return Forma::campana;
    }

    // Valori di partenza: tutto piatto.
    constexpr float frequenzaIniziale[numeroBande] = { 40.0f, 120.0f, 400.0f, 1500.0f, 5000.0f, 12000.0f };
    constexpr float qIniziale = 0.71f;

    namespace id
    {
        inline juce::String attiva (int b)     { return "attiva" + juce::String (b + 1); }
        inline juce::String frequenza (int b)  { return "frequenza" + juce::String (b + 1); }
        inline juce::String guadagno (int b)   { return "guadagno" + juce::String (b + 1); }
        inline juce::String q (int b)          { return "q" + juce::String (b + 1); }
        inline juce::String forma (int b)      { return "forma" + juce::String (b + 1); }   // solo la prima e l'ultima
        inline constexpr const char* ingresso = "ingresso";
        inline constexpr const char* uscita   = "uscita";
    }

    constexpr float guadagnoMassimo = 18.0f;

    // Un filtro del secondo ordine (formule di R. Bristow-Johnson), già diviso per a0.
    struct Coefficienti
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

        static Coefficienti calcola (Forma forma, double f, double guadagnoDb, double q, double fc)
        {
            f = juce::jlimit (10.0, fc * 0.49, f);
            auto A = std::pow (10.0, guadagnoDb / 40.0);
            auto w = juce::MathConstants<double>::twoPi * f / fc;
            auto cs = std::cos (w), sn = std::sin (w);
            auto alfa = sn / (2.0 * q);
            auto radice = 2.0 * std::sqrt (A) * alfa;
            double b0, b1, b2, a0, a1, a2;

            switch (forma)
            {
                case Forma::scaffaleBasso:
                    b0 = A * ((A + 1) - (A - 1) * cs + radice);
                    b1 = 2 * A * ((A - 1) - (A + 1) * cs);
                    b2 = A * ((A + 1) - (A - 1) * cs - radice);
                    a0 = (A + 1) + (A - 1) * cs + radice;
                    a1 = -2 * ((A - 1) + (A + 1) * cs);
                    a2 = (A + 1) + (A - 1) * cs - radice;
                    break;
                case Forma::scaffaleAlto:
                    b0 = A * ((A + 1) + (A - 1) * cs + radice);
                    b1 = -2 * A * ((A - 1) + (A + 1) * cs);
                    b2 = A * ((A + 1) + (A - 1) * cs - radice);
                    a0 = (A + 1) - (A - 1) * cs + radice;
                    a1 = 2 * ((A - 1) - (A + 1) * cs);
                    a2 = (A + 1) - (A - 1) * cs - radice;
                    break;
                case Forma::passaAlto:
                    b0 = (1 + cs) / 2; b1 = -(1 + cs); b2 = (1 + cs) / 2;
                    a0 = 1 + alfa; a1 = -2 * cs; a2 = 1 - alfa;
                    break;
                case Forma::passaBasso:
                    b0 = (1 - cs) / 2; b1 = 1 - cs; b2 = (1 - cs) / 2;
                    a0 = 1 + alfa; a1 = -2 * cs; a2 = 1 - alfa;
                    break;
                case Forma::campana:
                default:
                    b0 = 1 + alfa * A; b1 = -2 * cs; b2 = 1 - alfa * A;
                    a0 = 1 + alfa / A; a1 = -2 * cs; a2 = 1 - alfa / A;
                    break;
            }

            return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
        }

        // Il guadagno in dB alla frequenza f: serve solo per disegnare la curva.
        double decibelA (double f, double fc) const
        {
            auto w = juce::MathConstants<double>::twoPi * f / fc;
            auto z1 = std::polar (1.0, -w), z2 = z1 * z1;
            auto h = (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
            return 20.0 * std::log10 (juce::jmax (1.0e-9, std::abs (h)));
        }
    };
}
