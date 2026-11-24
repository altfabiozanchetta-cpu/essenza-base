#pragma once

#include "../comune/Essenza.h"

namespace campionatore
{
    using namespace essenza;

    namespace id
    {
        inline constexpr const char* nota        = "nota";          // la nota che suona il campione così com'è
        inline constexpr const char* accordatura = "accordatura";   // semitoni, con i centesimi
        inline constexpr const char* inizio      = "inizio";        // da 0 a 1, nella parte caricata
        inline constexpr const char* fine        = "fine";
        inline constexpr const char* loop        = "loop";          // da inizio a fine finché il tasto è giù
        inline constexpr const char* intero      = "intero";        // suona fino alla fine anche lasciando il tasto
        inline constexpr const char* attacco     = "attacco";
        inline constexpr const char* decadimento = "decadimento";
        inline constexpr const char* sostegno    = "sostegno";
        inline constexpr const char* rilascio    = "rilascio";
        inline constexpr const char* velocita    = "velocita";      // quanto conta la velocità: 0 = sempre pieno
        inline constexpr const char* volume      = "volume";
        inline constexpr const char* casella     = "casella";       // il numero del file di richiesta (vedi Elaborazione.h)
        inline constexpr const char* campione    = "campione";      // sola lettura: il testo è il nome del campione caricato
    }

    // C4 = 60, come in Essenza (midi_note_leggi) e nel Monitor MIDI.
    inline juce::String nomeNota (int nota)
    {
        static const char* nomi[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (nomi[((nota % 12) + 12) % 12]) + juce::String (nota / 12 - 1);
    }

    inline int daNomeNota (const juce::String& testo)
    {
        auto s = testo.trim();
        if (s.containsOnly ("0123456789"))
            return s.getIntValue();
        for (int n = 0; n < 128; ++n)
            if (nomeNota (n).equalsIgnoreCase (s))
                return n;
        return s.getIntValue();
    }

    // La cartella dove Essenza lascia le richieste: richiesta-<casella>.json con file, inizio e durata in secondi.
    inline juce::File cartellaRichieste()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Essenza").getChildFile ("Campionatore");
    }
}
