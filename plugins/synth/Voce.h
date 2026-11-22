#pragma once

#include "Parametri.h"
#include "../comune/Svf.h"

namespace synth
{
    // La correzione PolyBLEP: smussa il salto di una forma d'onda, così il dente di sega e la quadra non hanno aliasing udibile.
    inline float polyBlep (float t, float dt)
    {
        if (t < dt)        { t /= dt;             return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    // Un oscillatore: fase da 0 a 1, dt = frequenza / frequenza di campionamento.
    inline float onda (int forma, float t, float dt, float larghezza)
    {
        switch (forma)
        {
            case 0:  return 2.0f * t - 1.0f - polyBlep (t, dt);
            case 1:
            {
                auto v = t < larghezza ? 1.0f : -1.0f;
                auto t2 = t + 1.0f - larghezza;
                if (t2 >= 1.0f) t2 -= 1.0f;
                return v + polyBlep (t, dt) - polyBlep (t2, dt);
            }
            case 2:  return 1.0f - 4.0f * std::abs (t - 0.5f);   // le armoniche scendono di 12 dB per ottava: basta così
            default: return std::sin (juce::MathConstants<float>::twoPi * t);
        }
    }

    using essenza::Svf;   // in comune/Svf.h: tipo 0 passa-basso, 1 passa-alto, 2 passa-banda

    // ADSR con curve analogiche: attacco verso 1,3 (così arriva a 1 con la pendenza di un condensatore), decadimento e
    // rilascio esponenziali. Ripartendo non torna a zero: niente scatti.
    struct Inviluppo
    {
        enum Fase { ferma, attacco, decadimento, sostegno, rilascio };
        Fase fase = ferma;
        float livello = 0.0f;

        struct Coefficienti { float attacco = 0, decadimento = 0, sostegno = 1, rilascio = 0; };

        static float coefficiente (float secondi, float costanti, double fc)
        {
            return 1.0f - (float) std::exp (-costanti / (juce::jmax (0.0005, (double) secondi) * fc));
        }

        static Coefficienti calcola (float a, float d, float s, float r, double fc)
        {
            return { coefficiente (a, 1.466f, fc), coefficiente (d, 4.6f, fc), s, coefficiente (r, 4.6f, fc) };
        }

        void parti()     { fase = attacco; }
        void lascia()    { if (fase != ferma) fase = rilascio; }
        bool attivo() const { return fase != ferma; }

        inline float avanza (const Coefficienti& c)
        {
            switch (fase)
            {
                case attacco:
                    livello += (1.3f - livello) * c.attacco;
                    if (livello >= 1.0f) { livello = 1.0f; fase = decadimento; }
                    break;
                case decadimento:
                case sostegno:
                    livello += (c.sostegno - livello) * c.decadimento;
                    break;
                case rilascio:
                    livello -= livello * c.rilascio;
                    if (livello < 1.0e-4f) { livello = 0.0f; fase = ferma; }
                    break;
                case ferma:
                    break;
            }
            return livello;
        }
    };

    // Tutto quello che le voci leggono, calcolato una volta per blocco dai parametri.
    struct Impostazioni
    {
        int forma1 = 0, forma2 = 0, filtro = 0, unisono = 1;
        float semitoni2 = 0, fine2 = 0, larghezza = 0.5f;
        float livello1 = 1, livello2 = 0, sub = 0, rumore = 0;
        float taglio = 2000, k = 1.4f, kSecondo = 1.414f, saturazione = 0, spinta = 1, normaSpinta = 1;
        float inviluppo = 0, tastiera = 0, velFiltro = 0, velVolume = 0;
        float allargamento = 0, glideCoeff = 1;
        Inviluppo::Coefficienti eFiltro, eVolume;

        // Modulazioni globali di adesso (LFO, ruota, bend), aggiornate ogni passo di controllo.
        float semitoniGlobali = 0, semitoniFiltro = 0, larghezzaLfo = 0, tremolo = 1;
        double fc = 48000.0;
    };

    // Una voce: fino a quattro copie di ciascun oscillatore (unisono), il sub, il rumore, il filtro e due inviluppi.
    class Voce
    {
    public:
        int nota = -1;
        bool tasto = false, tenuta = false;   // tasto premuto; tenuta dal pedale
        uint32_t eta = 0;

        bool suona() const   { return volume.attivo(); }

        void parti (int n, float vel, float notaDiPartenza, bool daCapo)
        {
            if (! suona())
            {
                // Da ferma riparte pulita; mentre suona tiene fasi e filtro, così non scatta.
                for (auto& f : fasi1) f = 0.0f;
                for (auto& f : fasi2) f = 0.0f;
                for (int c = 1; c < unisonoMassimo; ++c)
                {
                    fasi1[c] = casuale.nextFloat();
                    fasi2[c] = casuale.nextFloat();
                }
                faseSub = 0.0f;
                for (auto& s : filtri) s.azzera();
                notaAdesso = notaDiPartenza;
            }
            nota = n;
            velocita = vel;
            tasto = true;
            tenuta = false;
            if (daCapo || ! suona())
            {
                filtroEnv.parti();
                volume.parti();
            }
        }

        void cambiaNota (int n)   { nota = n; }
        void lascia()             { tasto = false; filtroEnv.lascia(); volume.lascia(); }
        void ferma()              { volume = {}; filtroEnv = {}; nota = -1; tasto = tenuta = false; }

        // Aggiunge n campioni a sinistra e destra.
        void elabora (const Impostazioni& im, float* l, float* r, int n)
        {
            constexpr int passo = 16;   // il taglio e l'intonazione si ricalcolano ogni 16 campioni
            for (int inizio = 0; inizio < n && suona(); inizio += passo)
            {
                auto quanti = juce::jmin (passo, n - inizio);
                notaAdesso += ((float) nota - notaAdesso) * im.glideCoeff;

                auto base = notaAdesso + im.semitoniGlobali;
                auto f1 = 440.0f * std::exp2 ((base - 69.0f) / 12.0f);
                auto f2 = f1 * std::exp2 ((im.semitoni2 + im.fine2 * 0.01f) / 12.0f);
                auto pw = juce::jlimit (0.05f, 0.95f, im.larghezza + im.larghezzaLfo);

                auto velF = 1.0f - im.velFiltro + im.velFiltro * velocita;
                auto semitoniTaglio = filtroEnv.livello * im.inviluppo * semitoniInviluppo * velF
                                    + im.tastiera * (notaAdesso - 60.0f) + im.semitoniFiltro;
                auto taglio = juce::jlimit (20.0f, (float) im.fc * 0.45f, im.taglio * std::exp2 (semitoniTaglio / 12.0f));
                auto g = (float) std::tan (juce::MathConstants<double>::pi * taglio / im.fc);

                auto copie = im.unisono;
                auto norma = 1.0f / std::sqrt ((float) copie);
                float dt1[unisonoMassimo], dt2[unisonoMassimo], gl[unisonoMassimo], gr[unisonoMassimo];
                for (int c = 0; c < copie; ++c)
                {
                    auto pos = copie > 1 ? (float) c / (float) (copie - 1) * 2.0f - 1.0f : 0.0f;   // da -1 a 1
                    auto scarto = std::exp2 (pos * im.allargamento * 0.01f / 12.0f);
                    dt1[c] = (float) (f1 * scarto / im.fc);
                    dt2[c] = (float) (f2 / scarto / im.fc);
                    auto pan = (pos * 0.8f + 1.0f) * 0.25f * juce::MathConstants<float>::pi;   // legge a potenza costante
                    gl[c] = std::cos (pan) * juce::MathConstants<float>::sqrt2 * norma;
                    gr[c] = std::sin (pan) * juce::MathConstants<float>::sqrt2 * norma;
                }
                auto dtSub = (float) (f1 * 0.5 / im.fc);
                auto amp = (1.0f - im.velVolume + im.velVolume * velocita) * im.tremolo * 0.35f;

                for (int i = inizio; i < inizio + quanti; ++i)
                {
                    float sl = 0.0f, sr = 0.0f;
                    for (int c = 0; c < copie; ++c)
                    {
                        auto v = im.livello1 * onda (im.forma1, fasi1[c], dt1[c], pw)
                               + im.livello2 * onda (im.forma2, fasi2[c], dt2[c], pw);
                        sl += v * gl[c];
                        sr += v * gr[c];
                        fasi1[c] += dt1[c]; if (fasi1[c] >= 1.0f) fasi1[c] -= 1.0f;
                        fasi2[c] += dt2[c]; if (fasi2[c] >= 1.0f) fasi2[c] -= 1.0f;
                    }
                    auto centro = im.sub * onda (1, faseSub, dtSub, 0.5f) + im.rumore * (casuale.nextFloat() * 2.0f - 1.0f);
                    faseSub += dtSub; if (faseSub >= 1.0f) faseSub -= 1.0f;
                    sl = (sl + centro) * 0.5f;
                    sr = (sr + centro) * 0.5f;

                    filtroEnv.avanza (im.eFiltro);   // il taglio lo legge al passo successivo
                    auto ev = volume.avanza (im.eVolume) * amp;

                    l[i] += filtra (sl, 0, im, g) * ev;
                    r[i] += (copie > 1 ? filtra (sr, 1, im, g) : ultimoFiltrato) * ev;
                }
            }
        }

    private:
        float filtra (float x, int canale, const Impostazioni& im, float g)
        {
            // Saturazione: da 0 (niente) si passa con continuità alla tangente iperbolica, a parità di picco.
            if (im.saturazione > 0.0f)
                x += im.saturazione * (std::tanh (x * im.spinta) * im.normaSpinta - x);

            auto& a = filtri[canale * 2];
            float y;
            switch (im.filtro)
            {
                case 0:  y = filtri[canale * 2 + 1].elabora (a.elabora (x, g, im.k, 0), g, im.kSecondo, 0); break;
                case 1:  y = a.elabora (x, g, im.k, 0); break;
                case 2:  y = a.elabora (x, g, im.k, 1); break;
                default: y = a.elabora (x, g, im.k, 2); break;
            }
            ultimoFiltrato = y;
            return y;
        }

        float fasi1[unisonoMassimo] {}, fasi2[unisonoMassimo] {}, faseSub = 0.0f;
        Svf filtri[4];   // due per canale: il passa-basso 24 ne usa due in serie
        Inviluppo filtroEnv, volume;
        float velocita = 1.0f, notaAdesso = 60.0f, ultimoFiltrato = 0.0f;
        juce::Random casuale;
    };
}
