#pragma once

#include "../comune/Essenza.h"

namespace synth
{
    using namespace essenza;

    namespace id
    {
        // Oscillatori
        inline constexpr const char* forma1      = "forma1";
        inline constexpr const char* forma2      = "forma2";
        inline constexpr const char* semitoni2   = "semitoni2";
        inline constexpr const char* fine2       = "fine2";
        inline constexpr const char* larghezza   = "larghezza";
        inline constexpr const char* livello1    = "livello1";
        inline constexpr const char* livello2    = "livello2";
        inline constexpr const char* sub         = "sub";
        inline constexpr const char* rumore      = "rumore";
        // Filtro
        inline constexpr const char* filtro      = "filtro";
        inline constexpr const char* taglio      = "taglio";
        inline constexpr const char* risonanza   = "risonanza";
        inline constexpr const char* saturazione = "saturazione";
        inline constexpr const char* inviluppo   = "inviluppo";
        inline constexpr const char* tastiera    = "tastiera";
        inline constexpr const char* velFiltro   = "velfiltro";
        // Inviluppo del filtro e del volume
        inline constexpr const char* fAttacco    = "fattacco";
        inline constexpr const char* fDecadimento= "fdecadimento";
        inline constexpr const char* fSostegno   = "fsostegno";
        inline constexpr const char* fRilascio   = "frilascio";
        inline constexpr const char* vAttacco    = "vattacco";
        inline constexpr const char* vDecadimento= "vdecadimento";
        inline constexpr const char* vSostegno   = "vsostegno";
        inline constexpr const char* vRilascio   = "vrilascio";
        inline constexpr const char* velVolume   = "velvolume";
        // LFO
        inline constexpr const char* lfoForma    = "lfoforma";
        inline constexpr const char* lfoSincro   = "lfosincro";
        inline constexpr const char* lfoVelocita = "lfovelocita";
        inline constexpr const char* lfoIntonazione = "lfointonazione";
        inline constexpr const char* lfoFiltro   = "lfofiltro";
        inline constexpr const char* lfoLarghezza= "lfolarghezza";
        inline constexpr const char* lfoVolume   = "lfovolume";
        // Voci e uscita
        inline constexpr const char* modo        = "modo";
        inline constexpr const char* glide       = "glide";
        inline constexpr const char* unisono     = "unisono";
        inline constexpr const char* allargamento= "allargamento";
        inline constexpr const char* ruota       = "ruota";
        inline constexpr const char* chorus      = "chorus";
        inline constexpr const char* volume      = "volume";
    }

    inline juce::StringArray formeOscillatore()  { return { "Sega", "Quadra", "Triangolo", "Seno" }; }
    inline juce::StringArray tipiFiltro()         { return { "Passa-basso 24", "Passa-basso 12", "Passa-alto", "Passa-banda" }; }
    inline juce::StringArray formeLfo()           { return { "Seno", "Triangolo", "Sega", "Quadra", "Casuale" }; }
    inline juce::StringArray sincroLfo()          { return { "Libero", "1/1", "1/2", "1/4", "1/8", "1/16", "1/4 puntato", "1/8 terzina" }; }
    inline juce::StringArray modiVoci()           { return { "Poli", "Mono", "Legato" }; }

    // Quanti battiti dura un giro dell'LFO a tempo (indice di sincroLfo, da 1).
    inline double battitiLfo (int sincro)
    {
        const double battiti[] = { 0.0, 4.0, 2.0, 1.0, 0.5, 0.25, 1.5, 1.0 / 3.0 };
        return battiti[juce::jlimit (0, 7, sincro)];
    }

    constexpr int voci = 8;               // polifonia
    constexpr int unisonoMassimo = 4;
    constexpr float semitoniInviluppo = 48.0f;   // l'inviluppo del filtro al 100 % sposta il taglio di quattro ottave
}
