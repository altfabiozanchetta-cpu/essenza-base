#pragma once

#include <algorithm>
#include <cmath>

namespace essenza
{
    // Filtro a variabili di stato (TPT, «zero delay feedback», Zavalishin/Simper): stabile anche quando il taglio si muove in fretta.
    // g = tan (pi * taglio / fc), k = 1 / Q.
    struct Svf
    {
        enum Tipo { passaBasso, passaAlto, passaBanda };

        float ic1 = 0.0f, ic2 = 0.0f;
        void azzera() { ic1 = ic2 = 0.0f; }

        static float g (double taglio, double fc)   { return (float) std::tan (3.14159265358979 * std::min (taglio, fc * 0.45) / fc); }

        inline float elabora (float v0, float g, float k, int tipo)
        {
            auto a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            auto v3 = v0 - ic2;
            auto v1 = a1 * ic1 + a2 * v3;
            auto v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            if (tipo == passaBasso) return v2;
            if (tipo == passaAlto)  return v0 - k * v1 - v2;
            return v1 * k;   // passa-banda a 0 dB al centro
        }
    };
}
