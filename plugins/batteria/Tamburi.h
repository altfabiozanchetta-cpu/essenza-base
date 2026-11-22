#pragma once

#include "Parametri.h"
#include "../comune/Svf.h"

namespace batteria
{
    // Un pezzo della batteria, tutto sintetizzato: niente campioni. Ogni pezzo suona una cosa alla volta (un nuovo colpo
    // riparte da capo), il charleston chiuso soffoca quello aperto.
    class Tamburo
    {
    public:
        void prepara (int p, double frequenza)
        {
            pezzo = p;
            fc = frequenza;
            auto pan = (descrizioni[p].pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;   // potenza costante, 0 dB al centro
            gl = std::cos (pan) * juce::MathConstants<float>::sqrt2;
            gr = std::sin (pan) * juce::MathConstants<float>::sqrt2;
            attivo = false;
            seme = 0x9e3779b9u * (uint32_t) (p + 1);
        }

        // velocita da 0 a 1, livello lineare, semitoni di accordatura, lunghezza come fattore sulle code (1 = normale).
        void colpisci (float velocita, float livello, float semitoni, float lunghezza)
        {
            accordo = std::exp2 (semitoni / 12.0f);
            // Il livello di base di ogni pezzo, misurato perché a velocità piena i picchi stiano tra -6 (cassa) e -12 dBFS (charleston).
            static constexpr float base[pezzi] = { 0.5f, 0.45f, 0.84f, 0.57f, 0.57f, 0.33f, 0.33f, 0.26f };
            guadagno = (0.1f + 0.9f * std::pow (velocita, 1.3f)) * livello * base[pezzo];
            t = 0;
            attivo = true;
            corpo = rumore = 1.0f;
            altezza = 1.0f;
            for (auto& f : fasi) f = 0.0f;
            a.azzera();
            b.azzera();

            auto L = juce::jmax (0.05f, lunghezza);
            switch (pezzo)
            {
                case cassa:     impostaCode (0.55f * L, 0.004f, 0.035f); break;
                case rullante:  impostaCode (0.16f * L, 0.28f * L, 0.02f); break;
                case battimani: impostaCode (0.2f * L, 0.2f * L, 0.0f); break;
                case chiuso:    impostaCode (0.09f * L, 0.09f * L, 0.0f); break;
                case aperto:    impostaCode (0.55f * L, 0.55f * L, 0.0f); break;
                case tomBasso:
                case tomAlto:   impostaCode (0.45f * L, 0.06f, 0.05f); break;
                default:        impostaCode (1.8f * L, 1.8f * L, 0.0f); break;   // piatto
            }
        }

        // Il charleston aperto si chiude in 5 ms.
        void soffoca()
        {
            if (attivo)
                kCorpo = kRumore = coda (0.03f);
        }

        void elabora (float* l, float* r, int n)
        {
            if (! attivo)
                return;

            for (int i = 0; i < n; ++i)
            {
                auto v = campione() * guadagno;
                l[i] += v * gl;
                r[i] += v * gr;
                ++t;
            }
            if (corpo < 1.0e-4f && rumore < 1.0e-4f)
                attivo = false;
        }

        bool suona() const   { return attivo; }

    private:
        // Moltiplicatore per campione che porta a -60 dB in "secondi".
        float coda (float secondi) const   { return (float) std::exp (-6.9078 / (juce::jmax (0.001, (double) secondi) * fc)); }

        void impostaCode (float corpoS, float rumoreS, float altezzaS)
        {
            kCorpo = coda (corpoS);
            kRumore = coda (rumoreS);
            kAltezza = altezzaS > 0.0f ? (float) std::exp (-1.0 / (altezzaS * fc)) : 0.0f;
        }

        float bianco()
        {
            seme ^= seme << 13; seme ^= seme >> 17; seme ^= seme << 5;
            return (float) (int32_t) seme * (1.0f / 2147483648.0f);
        }

        float seno (int quale, float frequenza)
        {
            auto& f = fasi[quale];
            f += frequenza / (float) fc;
            if (f >= 1.0f) f -= 1.0f;
            return std::sin (juce::MathConstants<float>::twoPi * f);
        }

        // Sei quadre a rapporti non armonici: il suono metallico di charleston e piatti delle batterie elettroniche.
        float metallo()
        {
            static constexpr float frequenze[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
            float s = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                auto& f = fasi[k];
                f += frequenze[k] * accordo / (float) fc;
                if (f >= 1.0f) f -= 1.0f;
                s += f < 0.5f ? 1.0f : -1.0f;
            }
            return s * (1.0f / 6.0f);
        }

        float campione()
        {
            auto secondi = (float) t / (float) fc;
            float s = 0.0f;
            switch (pezzo)
            {
                case cassa:
                {
                    // Seno che scende da quasi tre volte la nota alla nota, più un clic breve.
                    auto f = 52.0f * accordo * (1.0f + 2.5f * altezza);
                    s = seno (0, f) * corpo + 0.25f * a.elabora (bianco(), Svf::g (3000.0, fc), 1.4f, Svf::passaAlto) * rumore;
                    break;
                }
                case rullante:
                {
                    auto f = 185.0f * accordo * (1.0f + 0.3f * altezza);
                    auto tono = 0.6f * seno (0, f) + 0.35f * seno (1, f * 1.78f);
                    auto fruscio = b.elabora (a.elabora (bianco(), Svf::g (1500.0 * accordo, fc), 1.0f, Svf::passaAlto),
                                              Svf::g (9000.0, fc), 1.4f, Svf::passaBasso);
                    s = 0.55f * tono * corpo + 0.9f * fruscio * rumore;
                    break;
                }
                case battimani:
                {
                    // Tre schiocchi a 9 ms l'uno dall'altro, poi la coda.
                    float inv;
                    if (secondi < 0.027f)
                        inv = std::exp (-std::fmod (secondi, 0.009f) / 0.0025f);
                    else
                        inv = corpo * 0.9f;
                    s = 1.6f * a.elabora (bianco(), Svf::g (1100.0 * accordo, fc), 0.5f, Svf::passaBanda) * inv;
                    break;
                }
                case chiuso:
                case aperto:
                {
                    auto m = 0.7f * metallo() + 0.3f * bianco();
                    m = b.elabora (a.elabora (m, Svf::g (7000.0 * accordo, fc), 1.0f, Svf::passaAlto),
                                   Svf::g (10500.0 * accordo, fc), 1.2f, Svf::passaBanda);
                    s = 1.1f * m * corpo;
                    break;
                }
                case tomBasso:
                case tomAlto:
                {
                    auto base = pezzo == tomBasso ? 98.0f : 150.0f;
                    auto f = base * accordo * (1.0f + 0.45f * altezza);
                    s = seno (0, f) * corpo + 0.08f * a.elabora (bianco(), Svf::g (2500.0, fc), 1.4f, Svf::passaBasso) * rumore;
                    break;
                }
                default:   // piatto
                {
                    auto m = 0.5f * metallo() + 0.5f * bianco();
                    m = b.elabora (a.elabora (m, Svf::g (4500.0 * accordo, fc), 1.0f, Svf::passaAlto),
                                   Svf::g (14000.0, fc), 1.4f, Svf::passaBasso);
                    // Un attacco un po' più forte, poi la coda lunga.
                    s = 0.8f * m * corpo * (1.0f + 1.5f * std::exp (-secondi / 0.015f));
                    break;
                }
            }

            corpo *= kCorpo;
            rumore *= kRumore;
            altezza *= kAltezza;
            return s;
        }

        int pezzo = cassa;
        double fc = 48000.0;
        float gl = 1.0f, gr = 1.0f;
        bool attivo = false;
        int64_t t = 0;
        float guadagno = 1.0f, accordo = 1.0f;
        float corpo = 0.0f, rumore = 0.0f, altezza = 0.0f;
        float kCorpo = 0.0f, kRumore = 0.0f, kAltezza = 0.0f;
        float fasi[6] {};
        essenza::Svf a, b;
        uint32_t seme = 0x9e3779b9u;
    };
}
