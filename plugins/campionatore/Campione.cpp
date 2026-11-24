#include "Campione.h"

namespace campionatore
{
    std::unique_ptr<Campione> leggiCampione (const juce::File& file, double inizio, double durata, juce::String& errore)
    {
        if (! file.existsAsFile())
        {
            errore = "il file non c'è: "_u + file.getFullPathName();
            return {};
        }

        juce::AudioFormatManager formati;
        formati.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> lettore (formati.createReaderFor (file));
        if (lettore == nullptr || lettore->sampleRate <= 0.0 || lettore->lengthInSamples <= 0)
        {
            errore = "non è un file audio che so leggere: "_u + file.getFileName();
            return {};
        }

        auto fr = lettore->sampleRate;
        auto totale = lettore->lengthInSamples;
        auto da = juce::jlimit ((juce::int64) 0, totale - 1, (juce::int64) std::llround (juce::jmax (0.0, inizio) * fr));
        auto quanti = durata > 0.0 ? (juce::int64) std::llround (durata * fr) : totale - da;
        quanti = juce::jmin (quanti, totale - da, (juce::int64) (secondiMassimi * fr));
        if (quanti < 2)
        {
            errore = "la parte scelta è vuota";
            return {};
        }

        auto c = std::make_unique<Campione>();
        c->file = file;
        c->frequenza = fr;
        c->inizioFile = da / fr;
        c->durataFile = durata > 0.0 ? quanti / fr : 0.0;

        auto canali = juce::jlimit (1, 2, (int) lettore->numChannels);
        c->dati.setSize (canali, (int) quanti);
        if (! lettore->read (&c->dati, 0, (int) quanti, da, true, canali > 1))
        {
            errore = "lettura non riuscita: "_u + file.getFileName();
            return {};
        }

        // La panoramica per l'interfaccia.
        c->panoramica.resize (Campione::colonne);
        for (int k = 0; k < Campione::colonne; ++k)
        {
            auto a = (int) ((juce::int64) k * quanti / Campione::colonne);
            auto b = juce::jmax (a + 1, (int) ((juce::int64) (k + 1) * quanti / Campione::colonne));
            float mn = 0.0f, mx = 0.0f;
            for (int ch = 0; ch < canali; ++ch)
            {
                auto r = c->dati.findMinMax (ch, a, b - a);
                mn = juce::jmin (mn, r.getStart());
                mx = juce::jmax (mx, r.getEnd());
            }
            c->panoramica[(size_t) k] = { mn, mx };
        }
        return c;
    }
}
