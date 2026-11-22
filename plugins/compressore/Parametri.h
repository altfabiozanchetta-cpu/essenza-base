#pragma once

#include "../comune/Essenza.h"

namespace compressore
{
    using namespace essenza;

    namespace id
    {
        inline constexpr const char* soglia     = "soglia";
        inline constexpr const char* rapporto   = "rapporto";
        inline constexpr const char* ginocchio  = "ginocchio";
        inline constexpr const char* attacco    = "attacco";
        inline constexpr const char* rilascio   = "rilascio";
        inline constexpr const char* guadagno   = "guadagno";
        inline constexpr const char* mix        = "mix";
    }

    // La curva statica con il ginocchio morbido: quanti dB escono per quelli che entrano (senza il guadagno di compenso).
    inline float uscitaDb (float ingressoDb, float soglia, float rapporto, float ginocchio)
    {
        auto sopra = ingressoDb - soglia;
        if (2.0f * sopra < -ginocchio)
            return ingressoDb;
        if (ginocchio > 0.0f && 2.0f * std::abs (sopra) <= ginocchio)
        {
            auto d = sopra + ginocchio * 0.5f;
            return ingressoDb + (1.0f / rapporto - 1.0f) * d * d / (2.0f * ginocchio);
        }
        return soglia + sopra / rapporto;
    }
}
