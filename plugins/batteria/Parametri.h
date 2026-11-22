#pragma once

#include "../comune/Essenza.h"

namespace batteria
{
    using namespace essenza;

    // Gli otto pezzi, sulle note General MIDI: le clip scritte per una batteria GM (e i MIDI di Suno) suonano al posto giusto.
    enum Pezzo { cassa, rullante, battimani, chiuso, aperto, tomBasso, tomAlto, piatto, pezzi };

    struct Descrizione
    {
        const char* nome;
        const char* breve;   // per i nomi dei parametri
        int nota;            // la nota principale
        float pan;           // da -1 a 1, dal punto di vista di chi ascolta
    };

    inline const Descrizione descrizioni[pezzi] =
    {
        { "Cassa",      "Cassa",      36,  0.0f  },
        { "Rullante",   "Rullante",   38,  0.0f  },
        { "Battimani",  "Battimani",  39, -0.15f },
        { "Charleston chiuso", "Chiuso", 42, 0.3f },
        { "Charleston aperto", "Aperto", 46, 0.3f },
        { "Tom basso",  "Tom basso",  45, -0.35f },
        { "Tom alto",   "Tom alto",   50,  0.35f },
        { "Piatto",     "Piatto",     49, -0.3f  },
    };

    // Quale pezzo suona una nota (anche le varianti GM vicine); -1 se nessuno.
    inline int pezzoDellaNota (int nota)
    {
        switch (nota)
        {
            case 35: case 36:                     return cassa;
            case 37: case 38: case 40:            return rullante;
            case 39:                              return battimani;
            case 42: case 44:                     return chiuso;
            case 46:                              return aperto;
            case 41: case 43: case 45: case 47:   return tomBasso;
            case 48: case 50:                     return tomAlto;
            case 49: case 51: case 52: case 53:
            case 55: case 57: case 59:            return piatto;
            default:                              return -1;
        }
    }

    namespace id
    {
        inline juce::String livello (int p)      { return "livello" + juce::String (p + 1); }
        inline juce::String accordatura (int p)  { return "accordatura" + juce::String (p + 1); }
        inline juce::String lunghezza (int p)    { return "lunghezza" + juce::String (p + 1); }
        inline constexpr const char* grinta      = "grinta";
        inline constexpr const char* volume      = "volume";
    }
}
