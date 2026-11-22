#include "Loudness.h"

namespace
{
    constexpr double assenza = -100.0;

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;

        double elabora (double x)
        {
            auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // La pesatura K di BS.1770: i coefficienti ricavati per qualunque frequenza di campionamento.
    Biquad filtroAlti (double fs)
    {
        const auto f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
        const auto k = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const auto vh = std::pow (10.0, g / 20.0);
        const auto vb = std::pow (vh, 0.4996667741545416);
        const auto a0 = 1.0 + k / q + k * k;

        Biquad f;
        f.b0 = (vh + vb * k / q + k * k) / a0;
        f.b1 = 2.0 * (k * k - vh) / a0;
        f.b2 = (vh - vb * k / q + k * k) / a0;
        f.a1 = 2.0 * (k * k - 1.0) / a0;
        f.a2 = (1.0 - k / q + k * k) / a0;
        return f;
    }

    Biquad filtroBassi (double fs)
    {
        const auto f0 = 38.13547087602444, q = 0.5003270373238773;
        const auto k = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const auto a0 = 1.0 + k / q + k * k;

        Biquad f;
        f.b0 = 1.0;
        f.b1 = -2.0;
        f.b2 = 1.0;
        f.a1 = 2.0 * (k * k - 1.0) / a0;
        f.a2 = (1.0 - k / q + k * k) / a0;
        return f;
    }

    double loudnessDaEnergia (double energia)
    {
        return energia > 0.0 ? -0.691 + 10.0 * std::log10 (energia) : assenza;
    }

    // Le energie su finestre di 'lunghezza' blocchi da 100 ms, con passo di 100 ms.
    std::vector<double> finestre (const std::vector<double>& blocchi, size_t lunghezza)
    {
        std::vector<double> risultato;

        if (blocchi.size() < lunghezza)
            return risultato;

        auto somma = 0.0;

        for (size_t i = 0; i < blocchi.size(); ++i)
        {
            somma += blocchi[i];

            if (i >= lunghezza)
                somma -= blocchi[i - lunghezza];

            if (i + 1 >= lunghezza)
                risultato.push_back (juce::jmax (0.0, somma) / (double) lunghezza);
        }

        return risultato;
    }

    double media (const std::vector<double>& v)
    {
        return v.empty() ? 0.0 : std::accumulate (v.begin(), v.end(), 0.0) / (double) v.size();
    }

    std::vector<double> sopra (const std::vector<double>& energie, double sogliaLufs)
    {
        std::vector<double> restano;

        for (auto e : energie)
            if (loudnessDaEnergia (e) > sogliaLufs)
                restano.push_back (e);

        return restano;
    }

    // Tabella del sovracampionamento 4x: sinc con finestra di Hann, 12 campioni per lato, per le tre posizioni tra due campioni.
    constexpr int latoSinc = 12;

    struct TabellaPiccoVero
    {
        std::array<std::array<double, (size_t) latoSinc * 2>, 3> h;

        TabellaPiccoVero()
        {
            const auto pi = juce::MathConstants<double>::pi;

            for (int fase = 0; fase < 3; ++fase)
            {
                auto frazione = (fase + 1) / 4.0;

                for (int k = 0; k < latoSinc * 2; ++k)
                {
                    auto d = (double) (k - latoSinc + 1) - frazione;
                    auto sinc = std::abs (d) < 1.0e-12 ? 1.0 : std::sin (pi * d) / (pi * d);
                    auto finestra = 0.5 + 0.5 * std::cos (pi * d / (double) latoSinc);
                    h[(size_t) fase][(size_t) k] = sinc * finestra;
                }
            }
        }
    };
}

MisuraAudio misuraFile (const juce::File& file)
{
    MisuraAudio m;

    juce::AudioFormatManager formati;
    formati.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> lettore (formati.createReaderFor (file));

    if (lettore == nullptr || lettore->lengthInSamples <= 0 || lettore->sampleRate <= 0.0)
        return m;

    static const TabellaPiccoVero tabella;

    const auto fs = lettore->sampleRate;
    const auto canali = juce::jlimit (1, 2, (int) lettore->numChannels);
    const auto perBlocco = juce::roundToInt (fs * 0.1);
    const auto storia = latoSinc * 2;

    std::vector<Biquad> alti ((size_t) canali, filtroAlti (fs)), bassi ((size_t) canali, filtroBassi (fs));
    std::vector<std::vector<double>> passato ((size_t) canali, std::vector<double> ((size_t) storia, 0.0));

    std::vector<double> blocchi;
    auto energiaBlocco = 0.0;
    auto contatoBlocco = 0;

    juce::AudioBuffer<float> buffer (2, 65536);
    juce::int64 posizione = 0;

    while (posizione < lettore->lengthInSamples)
    {
        auto quanti = (int) juce::jmin ((juce::int64) buffer.getNumSamples(), lettore->lengthInSamples - posizione);
        buffer.clear();
        lettore->read (&buffer, 0, quanti, posizione, true, canali > 1);
        posizione += quanti;

        for (int i = 0; i < quanti; ++i)
        {
            for (int c = 0; c < canali; ++c)
            {
                auto x = (double) buffer.getSample (c, i);
                auto assoluto = std::abs (x);

                m.picco = juce::jmax (m.picco, assoluto);

                if (assoluto >= 1.0)
                    ++m.tagliati;

                auto y = bassi[(size_t) c].elabora (alti[(size_t) c].elabora (x));
                energiaBlocco += y * y;

                // Il picco vero si calcola solo vicino a campioni già alti: tra due campioni non si sale di più del doppio.
                auto& p = passato[(size_t) c];
                std::move (p.begin() + 1, p.end(), p.begin());
                p.back() = x;

                auto vicino = juce::jmax (std::abs (p[(size_t) latoSinc - 1]), std::abs (p[(size_t) latoSinc]));

                if (vicino * 2.0 > m.piccoVero)
                    for (auto& fase : tabella.h)
                        m.piccoVero = juce::jmax (m.piccoVero, std::abs (std::inner_product (fase.begin(), fase.end(), p.begin(), 0.0)));
            }

            if (++contatoBlocco == perBlocco)
            {
                blocchi.push_back (energiaBlocco / (double) perBlocco);
                energiaBlocco = 0.0;
                contatoBlocco = 0;
            }
        }
    }

    m.piccoVero = juce::jmax (m.piccoVero, m.picco);
    m.durata = (double) lettore->lengthInSamples / fs;
    m.valida = true;

    // Integrato: blocchi di 400 ms, gate assoluto a -70 LUFS e relativo a -10 LU.
    auto momentanei = finestre (blocchi, 4);

    for (auto e : momentanei)
        m.lufsMomentaneo = juce::jmax (m.lufsMomentaneo, loudnessDaEnergia (e));

    auto sopraAssoluto = sopra (momentanei, -70.0);

    if (! sopraAssoluto.empty())
    {
        auto soglia = loudnessDaEnergia (media (sopraAssoluto)) - 10.0;
        auto restano = sopra (sopraAssoluto, soglia);

        if (! restano.empty())
            m.lufs = loudnessDaEnergia (media (restano));
    }

    // Loudness range (EBU 3342): finestre di 3 s, gate relativo a -20 LU, dal 10° al 95° percentile.
    auto brevi = finestre (blocchi, 30);

    for (auto e : brevi)
        m.lufsBreve = juce::jmax (m.lufsBreve, loudnessDaEnergia (e));

    auto breviSopra = sopra (brevi, -70.0);

    if (! breviSopra.empty())
    {
        auto restano = sopra (breviSopra, loudnessDaEnergia (media (breviSopra)) - 20.0);

        if (restano.size() > 1)
        {
            std::sort (restano.begin(), restano.end());
            auto percentile = [&restano] (double p) { return loudnessDaEnergia (restano[(size_t) std::lround ((double) (restano.size() - 1) * p)]); };
            m.gamma = percentile (0.95) - percentile (0.10);
        }
    }

    return m;
}
