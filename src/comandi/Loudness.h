#pragma once

#include <JuceHeader.h>

// Misura un file audio secondo ITU-R BS.1770 ed EBU R128: quello che serve a dire se un mix è troppo forte.
struct MisuraAudio
{
    bool valida = false;
    double durata = 0.0;
    double picco = 0.0;           // il campione più alto, 1.0 = 0 dBFS
    double piccoVero = 0.0;       // true peak: anche tra un campione e l'altro, con sovracampionamento 4x
    juce::int64 tagliati = 0;     // campioni a 0 dBFS o oltre
    double lufs = -100.0;         // integrato, con il gate
    double lufsMomentaneo = -100.0, lufsBreve = -100.0;   // i massimi su 400 ms e su 3 s
    double gamma = 0.0;           // loudness range in LU
};

MisuraAudio misuraFile (const juce::File&);
