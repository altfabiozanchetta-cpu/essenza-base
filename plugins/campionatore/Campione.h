#pragma once

#include "Parametri.h"

namespace campionatore
{
    // Un campione in memoria: la parte scelta di un file audio, al massimo due canali, alla frequenza del file
    // (le voci ricampionano mentre suonano). Si crea sul message thread e poi non cambia più.
    struct Campione
    {
        juce::AudioBuffer<float> dati;
        double frequenza = 48000.0;
        juce::File file;
        double inizioFile = 0.0, durataFile = 0.0;   // in secondi, la parte del file caricata (durata 0 = fino alla fine)

        // Per disegnare: minimo e massimo (dei due canali) per ognuna delle colonne.
        static constexpr int colonne = 1024;
        std::vector<std::pair<float, float>> panoramica;

        int lunghezza() const        { return dati.getNumSamples(); }
        double secondi() const       { return lunghezza() / frequenza; }
        juce::String nome() const    { return file.getFileNameWithoutExtension(); }
    };

    // Il limite: dieci minuti stereo a 48 kHz sono 230 MB in memoria.
    inline constexpr double secondiMassimi = 600.0;

    // Legge il file (WAV, AIFF, FLAC, Ogg; MP3 dove Windows lo sa leggere). Se non riesce, il motivo va in errore.
    std::unique_ptr<Campione> leggiCampione (const juce::File&, double inizio, double durata, juce::String& errore);
}
